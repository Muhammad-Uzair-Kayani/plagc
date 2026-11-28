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
#include <OgreTextureFilters.h>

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

    void OgreResourceManager::AddResourceLocation(const std::string& path, const std::string& group, bool recursive)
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
        if (handle != MakeAssetHandle(MakeResourceKey("Mesh", name, group))) throw std::invalid_argument("Invalid resource identity");
        const std::string key = MakeKey(name, group);
        if (const ResourceHandle existing = GetMesh(name, group)) return existing;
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

    ResourceHandle OgreResourceManager::LoadTexture(ResourceHandle handle, const std::string& name, const std::string& group, TextureUsage usage)
    {
        if (name.empty()) throw std::invalid_argument("Texture name cannot be empty");
        if (handle != MakeAssetHandle(MakeResourceKey("Tex", name, group))) throw std::invalid_argument("Invalid resource identity");
        const std::string key = MakeKey(name, group);
        if (const ResourceHandle existing = GetTexture(name, group))
        {
            if (Require(existing, Kind::Texture).Usage != usage)
                throw std::runtime_error("Texture already loaded with a different usage: " + name);
            return existing;
        }

        if (m_Resources.contains(handle)) throw std::runtime_error("Resource handle collision");
        if (auto it = m_TextureAliases.find(name); it != m_TextureAliases.end())
        {
            if (it->second.first != group || it->second.second != usage)
                throw std::runtime_error("Texture alias already associated with another group or usage: " + name);
        }

        PrepareGroup(group);
        if (!m_GroupManager->resourceExists(group, name))
            throw std::runtime_error("Texture file not found: " + group + "/" + name);

        Ogre::uint32 flags = Ogre::TextureFlags::AutomaticBatching;
        Ogre::uint32 filters = Ogre::TextureFilter::TypeGenerateDefaultMipmaps;
        if (usage == TextureUsage::ColorSRGB) flags |= Ogre::TextureFlags::PrefersLoadingFromFileAsSRGB;
        if (usage == TextureUsage::Normal) filters |= Ogre::TextureFilter::TypePrepareForNormalMapping;

        // Retain the alias association even if residency fails or the logical handle is released.
        m_TextureAliases.try_emplace(name, group, usage);
        Ogre::TextureGpu* texture = m_TextureManager->createOrRetrieveTexture(
            name, Ogre::GpuPageOutStrategy::Discard, flags, Ogre::TextureTypes::Type2D, group, filters);
        if (!texture) throw std::runtime_error("Failed to create texture: " + name);

        texture->scheduleTransitionTo(Ogre::GpuResidency::Resident);
        texture->waitForData();
        if (!texture->isDataReady()) throw std::runtime_error("Texture data is not ready: " + name);

        m_Resources.emplace(handle, ResourceRecord{ Kind::Texture, name, group, usage, nullptr, MakeUnique<OgreTexture>(name, texture) });
        try { m_TexturesByName.emplace(key, handle); }
        catch (...) { m_Resources.erase(handle); throw; }
        return handle;
    }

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

    void OgreResourceManager::ReleaseResource(ResourceHandle handle)
    {
        const auto it = m_Resources.find(handle);
        if (it == m_Resources.end()) throw std::runtime_error("Invalid or released resource handle");

        const std::string key = MakeKey(it->second.Name, it->second.Group);
        if (it->second.Type == Kind::Mesh) m_MeshesByName.erase(key);
        else m_TexturesByName.erase(key);
        m_Resources.erase(it); // Never forcibly destroy native resources still referenced elsewhere.
    }
}
