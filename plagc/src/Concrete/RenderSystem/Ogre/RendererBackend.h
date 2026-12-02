#pragma once
#include "Contracts/RenderSystem/RendererBackend.h"
#include "Core/Core.h"

namespace Ogre { class Root; class VulkanPlugin; class Window; class RenderSystem; }
namespace plagc
{
    class Window;
    class OgreRendererBackend final : public RendererBackend
    {
    public:

        OgreRendererBackend(RenderingAPI api, Window* window);
        ~OgreRendererBackend() override;

        RenderingAPI GetAPI() const noexcept override { return m_API; }
        GraphicsDeviceInfo GetDeviceInfo() const override;
        void RenderFrame() override;
        void OnWindowResize() override;
        void SetVSync(bool enabled) override;
        bool GetVSync() const override;
        void SetResolution(std::uint32_t width, std::uint32_t height) override;
        void SetFullscreen(bool enabled, std::uint32_t width, std::uint32_t height) override;
        Ogre::Root& GetOgreRoot() const { return *m_Root; }
        Ogre::Window& GetOgreWindow() const { return *m_RenderWindow; }

    private:
        
        void InitWindow(Window* window);
        void Shutdown();
        RenderingAPI m_API;
        Owner<Ogre::VulkanPlugin> m_VulkanPlugin;
        Owner<Ogre::Root> m_Root;
        Ogre::Window* m_RenderWindow = nullptr;

    };
}
