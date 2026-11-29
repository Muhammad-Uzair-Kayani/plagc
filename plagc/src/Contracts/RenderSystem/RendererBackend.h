#pragma once
#include "Core/Config.h"
#include <cstdint>
#include <string>

namespace plagc
{
    struct GraphicsDeviceInfo
    {
        std::string RenderSystem;
        std::string DeviceName;
        std::uint32_t MaxTexture2D = 0;
        std::uint32_t MaxCubemap = 0;
        std::uint32_t MaxRenderTargets = 0;
    };

    class RendererBackend
    {
    public:
        virtual ~RendererBackend() = default;
        virtual RenderingAPI GetAPI() const noexcept = 0;
        virtual GraphicsDeviceInfo GetDeviceInfo() const = 0;
        virtual void RenderFrame() = 0;
        virtual void OnWindowResize() = 0;
        virtual void SetVSync(bool enabled) = 0;
        virtual bool GetVSync() const = 0;
        // Native requests only. OS-window/event coordination is deferred.
        virtual void SetResolution(std::uint32_t width, std::uint32_t height) = 0;
        virtual void SetFullscreen(bool enabled, std::uint32_t width, std::uint32_t height) = 0;
    };
}
