#pragma once
#include "Core/Core.h"
#include "Contracts/RenderSystem/Mesh.h"
#include "Contracts/RenderSystem/Texture.h"

#include <cstdint>
#include <string>

namespace plagc
{
    using ResourceHandle = std::uint64_t;
    constexpr ResourceHandle InvalidResource = 0;

    enum class TextureUsage
    {
        ColorSRGB,
        Linear,
        Normal
    };

    class ResourceManager
    {
    public:
        virtual ~ResourceManager() = default;

        static ResourceManager& Get();
        static void Shutdown();

        virtual void AddResourceLocation(const std::string& path, const std::string& group = "General", bool recursive = false) = 0;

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
        virtual void ReleaseResource(ResourceHandle handle) = 0;

    protected:
        ResourceManager() = default;
    };
}
