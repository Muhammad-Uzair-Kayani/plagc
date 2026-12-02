#include "pch.h"
#include "ResourceManager.h"
#include "Mesh.h"
#include "Texture.h"
#include "AssetManager/AssetHandle.h"

#include <OgreRoot.h>
#include <OgreRenderSystem.h>
#include <OgreResourceGroupManager.h>
#include <OgreMeshManager2.h>
#include <OgreTextureGpuManager.h>
#include <OgreTextureGpu.h>
#include <OgreRenderSystemCapabilities.h>
#include <OgreTextureFilters.h>
#include <OgrePixelFormatGpuUtils.h>

#include <filesystem>
#include <stdexcept>
#include <utility>

namespace plagc
{
    OgreResourceManager::OgreResourceManager()
    {
        Ogre::Root* root = Ogre::Root::getSingletonPtr();
        if (!root || !root->isInitialised() || !root->getRenderSystem())
            throw std::runtime_error("Initialize Ogre Root and RenderSystem before ResourceManager");

        m_GroupManager = &Ogre::ResourceGroupManager::getSingleton();
        m_TextureManager = root->getRenderSystem()->getTextureGpuManager();
        if (!m_TextureManager)
            throw std::runtime_error("Ogre TextureGpuManager is unavailable");
    }

    OgreResourceManager::~OgreResourceManager()
    {
        m_Resources.clear(); // Ogre managers and scene resources must outlive this object.
        m_MeshesByName.clear();
        m_TexturesByName.clear();
    }

    std::string OgreResourceManager::MakeKey(const std::string& name, const std::string& group)
    {
        return MakeResourceKey("", name, group);
    }

    void OgreResourceManager::RegisterResourceLocation(const std::string& path, const std::string& group, bool recursive)
    {
        namespace fs = std::filesystem;
        if (path.empty() || group.empty()) throw std::invalid_argument("Resource path and group cannot be empty");

        const fs::path absolutePath = fs::absolute(fs::path(path)).lexically_normal();
        if (!fs::is_directory(absolutePath))
            throw std::runtime_error("Resource directory not found: " + absolutePath.string());

        const Ogre::String location = absolutePath.generic_string();
        if (!m_GroupManager->resourceGroupExists(group)) m_GroupManager->createResourceGroup(group);
        if (!m_GroupManager->resourceLocationExists(location, group))
            m_GroupManager->addResourceLocation(location, "FileSystem", group, recursive, true);
    }

    void OgreResourceManager::PrepareGroup(const std::string& group)
    {
        if (group.empty() || !m_GroupManager->resourceGroupExists(group))
            throw std::runtime_error("Unknown resource group: " + group);
        if (!m_GroupManager->isResourceGroupInitialised(group))
            m_GroupManager->initialiseResourceGroup(group, false);
    }

    ResourceHandle OgreResourceManager::LoadMesh(ResourceHandle handle, const std::string& name, const std::string& group)
    {
        if (name.empty()) throw std::invalid_argument("Mesh name cannot be empty");
        if (!handle || m_RetiredHandles.contains(handle)) throw std::invalid_argument("Invalid or retired resource identity");
        const std::string key = MakeKey(name, group);
        if (const ResourceHandle existing = GetMesh(name, group)) { if (existing != handle) throw std::invalid_argument("Mesh name already registered with another identity"); return existing; }
        if (m_Resources.contains(handle)) throw std::runtime_error("Resource handle collision");

        PrepareGroup(group);
        if (!m_GroupManager->resourceExists(group, name))
            throw std::runtime_error("Mesh file not found: " + group + "/" + name);

        Ogre::MeshPtr mesh = Ogre::MeshManager::getSingleton().load(name, group);
        if (!mesh) throw std::runtime_error("Failed to load mesh: " + name);

        m_Resources.emplace(handle, ResourceRecord{ Kind::Mesh, name, group, TextureUsage::Linear, MakeUnique<OgreMesh>(name, mesh), nullptr });
        try { m_MeshesByName.emplace(key, handle); }
        catch (...) { m_Resources.erase(handle); throw; }
        return handle;
    }

    ResourceHandle OgreResourceManager::LoadTexture(ResourceHandle handle, const std::string& name, const std::string& group, TextureUsage usage, TextureKind kind)
    {
        if (group=="plagc.RenderTargets") throw std::invalid_argument("Reserved render texture group");
        ValidateTextureKind(kind);
        if (usage < TextureUsage::ColorSRGB || usage > TextureUsage::Normal || (kind==TextureKind::Cubemap && usage==TextureUsage::Normal) || (kind==TextureKind::Lookup2D && usage!=TextureUsage::Linear)) throw std::invalid_argument("Invalid texture usage");
        if (name.empty() || name.starts_with("plagc.")) throw std::invalid_argument("Empty or reserved texture name");
        if (!handle || m_RetiredHandles.contains(handle)) throw std::invalid_argument("Invalid or retired resource identity");
        const std::string key = MakeKey(name, group);
        if (const ResourceHandle existing = GetTexture(name, group))
        {
            if (existing != handle) throw std::invalid_argument("Texture name already registered with another identity");
            if (Require(existing, Kind::Texture).Usage != usage || Require(existing, Kind::Texture).TextureType != kind)
                throw std::runtime_error("Texture already loaded with a different usage: " + name);
            return existing;
        }

        if (m_Resources.contains(handle)) throw std::runtime_error("Resource handle collision");
        PrepareGroup(group);
        if (!m_GroupManager->resourceExists(group, name))
            throw std::runtime_error("Texture file not found: " + group + "/" + name);

        Ogre::uint32 flags = kind==TextureKind::Texture2D ? Ogre::TextureFlags::AutomaticBatching : 0u;
        Ogre::uint32 filters = Ogre::TextureFilter::TypeGenerateDefaultMipmaps;
        if (usage == TextureUsage::ColorSRGB) flags |= Ogre::TextureFlags::PrefersLoadingFromFileAsSRGB;
        if (usage == TextureUsage::Normal) filters |= Ogre::TextureFilter::TypePrepareForNormalMapping;

        // A private alias lets Ogre reclaim pooled slices without affecting a script
        // or another group that loads the same filename independently.
        const auto nativeType = kind==TextureKind::Cubemap ? Ogre::TextureTypes::TypeCube : kind==TextureKind::Texture2DArray ? Ogre::TextureTypes::Type2DArray : Ogre::TextureTypes::Type2D;
        auto* texture = m_TextureManager->createTexture(name, "plagc.FileTexture."+std::to_string(handle),
            Ogre::GpuPageOutStrategy::Discard, flags, nativeType, group, filters);
        if (!texture) throw std::runtime_error("Failed to create texture: " + name);

        try {
            texture->scheduleTransitionTo(Ogre::GpuResidency::Resident);
            texture->waitForData();
            if (!texture->isDataReady()) throw std::runtime_error("Texture data is not ready: " + name);
            if (kind==TextureKind::Lookup2D && (texture->hasAutomaticBatching() || Ogre::PixelFormatGpuUtils::isSRgb(texture->getPixelFormat()))) throw std::runtime_error("Lookup texture must be standalone and linear");
            if (texture->getTextureType()!=nativeType) throw std::runtime_error("Loaded texture type differs from requested kind: " + name);

            m_Resources.emplace(handle, ResourceRecord{ Kind::Texture, name, group, usage, nullptr, MakeUnique<OgreTexture>(name, texture,false,kind==TextureKind::Lookup2D), kind,0,true });
            try { m_TexturesByName.emplace(key, handle); }
            catch (...) { m_Resources.erase(handle); throw; }
        } catch (...) { m_TextureManager->destroyTexture(texture); throw; }
        return handle;
    }

    ResourceHandle OgreResourceManager::CreateRenderTexture(ResourceHandle h,const std::string& name,const RenderTextureSettings& s)
    {
        ValidateRenderTextureSettings(s);
        const std::string group="plagc.RenderTargets";
        if (!h || m_RetiredHandles.contains(h) || name.empty() || HasResource(h) || GetTexture(name,group)) throw std::invalid_argument("Duplicate or invalid render texture");
        const auto maxSize=Ogre::Root::getSingleton().getRenderSystem()->getCapabilities()->getMaximumResolution2D();
        if (maxSize && (s.Width>maxSize || s.Height>maxSize)) throw std::invalid_argument("Render texture exceeds device limits");
        auto format=s.Format==RenderTextureFormat::RGBA8SRGB?Ogre::PFG_RGBA8_UNORM_SRGB:s.Format==RenderTextureFormat::RGBA16Float?Ogre::PFG_RGBA16_FLOAT:Ogre::PFG_RGBA8_UNORM;
        auto usage=s.Format==RenderTextureFormat::RGBA8SRGB?TextureUsage::ColorSRGB:TextureUsage::Linear;
        auto* tex=m_TextureManager->createTexture("plagc.RTT."+std::to_string(h),Ogre::GpuPageOutStrategy::Discard,Ogre::TextureFlags::RenderToTexture,Ogre::TextureTypes::Type2D);
        try {
            tex->setResolution(s.Width,s.Height); tex->setPixelFormat(format); tex->setNumMipmaps(1u);
            tex->scheduleTransitionTo(Ogre::GpuResidency::Resident); tex->waitForData();
            if (!tex->isDataReady()) throw std::runtime_error("Render texture not ready");
            m_Resources.emplace(h,ResourceRecord{Kind::Texture,name,group,usage,nullptr,MakeUnique<OgreTexture>(name,tex,true)});
            m_TexturesByName.emplace(MakeKey(name,group),h);
        } catch (...) { m_Resources.erase(h); m_TextureManager->destroyTexture(tex); throw; }
        return h;
    }
    void OgreResourceManager::RetainTexture(ResourceHandle h)
    {
        if (!GetTexture(h)) throw std::invalid_argument("Expected live texture");
        ++m_Resources.at(h).References;
    }
    void OgreResourceManager::ReleaseTextureReference(ResourceHandle h) noexcept
    { auto it=m_Resources.find(h); if (it!=m_Resources.end() && it->second.References) --it->second.References; }
    void OgreResourceManager::RetainRenderTarget(ResourceHandle h)
    {
        auto* texture=GetTexture(h);
        if (!texture || !texture->GetMetadata().RenderTarget) throw std::invalid_argument("Expected live render texture");
        RetainTexture(h);
    }
    void OgreResourceManager::ReleaseRenderTarget(ResourceHandle h) noexcept
    { ReleaseTextureReference(h); }

    ResourceHandle OgreResourceManager::GetMesh(const std::string& name, const std::string& group) const
    {
        const auto it = m_MeshesByName.find(MakeKey(name, group));
        return it == m_MeshesByName.end() ? InvalidResource : it->second;
    }

    ResourceHandle OgreResourceManager::GetTexture(const std::string& name, const std::string& group) const
    {
        const auto it = m_TexturesByName.find(MakeKey(name, group));
        return it == m_TexturesByName.end() ? InvalidResource : it->second;
    }

    bool OgreResourceManager::HasResource(ResourceHandle handle) const
    {
        return m_Resources.contains(handle);
    }

    const OgreResourceManager::ResourceRecord& OgreResourceManager::Require(ResourceHandle handle, Kind type) const
    {
        const auto it = m_Resources.find(handle);
        if (it == m_Resources.end() || it->second.Type != type)
            throw std::runtime_error("Invalid resource handle or incorrect resource type");
        return it->second;
    }

    Mesh* OgreResourceManager::GetMesh(ResourceHandle handle) const
    {
        auto it = m_Resources.find(handle);
        return it == m_Resources.end() ? nullptr : it->second.MeshObject.get();
    }

    Texture* OgreResourceManager::GetTexture(ResourceHandle handle) const
    {
        auto it = m_Resources.find(handle);
        return it == m_Resources.end() ? nullptr : it->second.TextureObject.get();
    }

    void OgreResourceManager::UnloadResource(ResourceHandle handle)
    {
        const auto it = m_Resources.find(handle);
        if (it == m_Resources.end()) throw std::runtime_error("Invalid or released resource handle");

        const std::string key = MakeKey(it->second.Name, it->second.Group);
        // Reserve the retired identity before changing native state. A rejected release remains retryable.
        m_RetiredHandles.insert(handle);
        try {
            if (it->second.References) throw std::logic_error("Texture is referenced by a workspace or pipeline");
            // Never destroy a native texture still observed by a material/light/compute pass.
            // File-backed aliases may also be referenced by Ogre scripts without a PLAGC handle.
            if (it->second.Type == Kind::Texture) {
                auto& wrapper=static_cast<OgreTexture&>(*it->second.TextureObject);
                auto* native=wrapper.GetOgreTexture();
                if (!native->getListeners().empty())
                    throw std::logic_error("Texture has native consumers; detach them before releasing");
                // Destroy only private native aliases (and render targets).
                if (wrapper.GetMetadata().RenderTarget || it->second.OwnsNativeTexture) m_TextureManager->destroyTexture(native);
            } else {
                const auto& mesh=static_cast<OgreMesh&>(*it->second.MeshObject).GetOgreMesh();
                const auto managerAndWrapperRefs=static_cast<long>(
                    Ogre::ResourceGroupManager::RESOURCE_SYSTEM_NUM_REFERENCE_COUNTS)+1;
                if (mesh.use_count()>managerAndWrapperRefs)
                    throw std::logic_error("Mesh is still referenced by a native consumer");
                Ogre::MeshManager::getSingleton().remove(mesh->getHandle());
            }
        } catch (...) { m_RetiredHandles.erase(handle); throw; }
        if (it->second.Type == Kind::Mesh) m_MeshesByName.erase(key);
        else m_TexturesByName.erase(key);
        m_Resources.erase(it); // Never forcibly destroy native resources still referenced elsewhere.
    }
}
