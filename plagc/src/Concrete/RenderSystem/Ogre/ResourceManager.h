#pragma once
#include "Contracts/RenderSystem/ResourceManager.h"


#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace Ogre
{
    class ResourceGroupManager;
    class TextureGpu;
    class TextureGpuManager;
}

namespace plagc
{
    class OgreResourceManager final : public ResourceManager
    {
        friend class ResourceManager;

    public:
        ~OgreResourceManager() override;

        void RegisterResourceLocation(const std::string& path, const std::string& group = "General", bool recursive = false) override;

        ResourceHandle LoadMesh(ResourceHandle handle, const std::string& name, const std::string& group = "General") override;
        ResourceHandle LoadTexture(ResourceHandle handle, const std::string& name, const std::string& group = "General", TextureUsage usage = TextureUsage::ColorSRGB, TextureKind kind = TextureKind::Texture2D) override;

        ResourceHandle CreateRenderTexture(ResourceHandle,const std::string&,const RenderTextureSettings&) override;
        void RetainTexture(ResourceHandle) override;
        void ReleaseTextureReference(ResourceHandle) noexcept override;
        void RetainRenderTarget(ResourceHandle) override;
        void ReleaseRenderTarget(ResourceHandle) noexcept override;
        ResourceHandle GetMesh(const std::string& name, const std::string& group = "General") const override;
        ResourceHandle GetTexture(const std::string& name, const std::string& group = "General") const override;
        bool HasResource(ResourceHandle handle) const override;
        void UnloadResource(ResourceHandle handle) override;

        Mesh* GetMesh(ResourceHandle handle) const override;
        Texture* GetTexture(ResourceHandle handle) const override;

    private:
        OgreResourceManager();

        enum class Kind { Mesh, Texture };

        struct ResourceRecord
        {
            Kind Type;
            std::string Name;
            std::string Group;
            TextureUsage Usage = TextureUsage::ColorSRGB;
            Owner<Mesh> MeshObject;
            Owner<Texture> TextureObject;
            TextureKind TextureType = TextureKind::Texture2D;
            std::size_t References=0;
            bool OwnsNativeTexture=false;
        };

        static std::string MakeKey(const std::string& name, const std::string& group);
        void PrepareGroup(const std::string& group);
        const ResourceRecord& Require(ResourceHandle handle, Kind type) const;

        Ogre::ResourceGroupManager* m_GroupManager = nullptr;
        Ogre::TextureGpuManager* m_TextureManager = nullptr;
        std::unordered_map<ResourceHandle, ResourceRecord> m_Resources;
        std::unordered_set<ResourceHandle> m_RetiredHandles;
        std::unordered_map<std::string, ResourceHandle> m_MeshesByName;
        std::unordered_map<std::string, ResourceHandle> m_TexturesByName;
        // Native texture aliases can survive logical release.
    };
}
