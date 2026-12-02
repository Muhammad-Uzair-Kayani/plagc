#pragma once
#include "Core/Core.h"
#include "Contracts/RenderSystem/Mesh.h"
#include "Contracts/RenderSystem/Texture.h"

#include "AssetManager/ResourceHandle.h"
#include "AssetManager/AssetState.h"
#include <mutex>
#include <unordered_map>
#include <optional>
#include <cstdint>
#include <string>

namespace plagc
{
    class ResourceManager
    {
    public:
        virtual ~ResourceManager() = default;

        static ResourceManager& Get();
        static void Shutdown();

        // Renderer-side execution. Native pointers are confined to the renderer-owning thread.
        virtual void RegisterResourceLocation(const std::string& path, const std::string& group = "General", bool recursive = false) = 0;

        virtual ResourceHandle LoadMesh(ResourceHandle handle, const std::string& name, const std::string& group = "General") = 0;
        virtual ResourceHandle LoadTexture(ResourceHandle handle, const std::string& name, const std::string& group = "General", TextureUsage usage = TextureUsage::ColorSRGB, TextureKind kind = TextureKind::Texture2D) = 0;

        virtual ResourceHandle CreateRenderTexture(ResourceHandle handle, const std::string& name, const RenderTextureSettings& settings) = 0;
        // Workspace references block logical release, including disabled workspaces.
        virtual void RetainTexture(ResourceHandle handle) = 0;
        virtual void ReleaseTextureReference(ResourceHandle handle) noexcept = 0;
        virtual void RetainRenderTarget(ResourceHandle handle) = 0;
        virtual void ReleaseRenderTarget(ResourceHandle handle) noexcept = 0;

        virtual ResourceHandle GetMesh(const std::string& name, const std::string& group = "General") const = 0;
        virtual ResourceHandle GetTexture(const std::string& name, const std::string& group = "General") const = 0;
        virtual Mesh* GetMesh(ResourceHandle handle) const = 0;
        virtual Texture* GetTexture(ResourceHandle handle) const = 0;
        virtual bool HasResource(ResourceHandle handle) const = 0;
        virtual void UnloadResource(ResourceHandle handle) = 0;

    protected:
        ResourceManager() = default;
    };
}
