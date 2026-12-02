#include "pch.h"
#include "RendererBackend.h"
#include "Contracts/Platforms/Window.h"
#include <Ogre.h>
#include <OgreAbiUtils.h>
#include <OgreVulkanPlugin.h>
#include <OgreRenderSystem.h>
#include <OgreRenderSystemCapabilities.h>
#include <OgreWindow.h>
#include <stdexcept>
#ifdef _WIN32
#define GLFW_EXPOSE_NATIVE_WIN32
#include "Concrete/Platforms/Windows/WindowsWindow.h"
#include <GLFW/glfw3native.h>
#endif

namespace plagc
{
    OgreRendererBackend::OgreRendererBackend(RenderingAPI api, Window* window) : m_API(api)
    {
        if (!window) throw std::invalid_argument("Window is required");
        if (api != RenderingAPI::Vulkan) throw std::invalid_argument("Only Vulkan is built into this backend");
        if (Ogre::Root::getSingletonPtr()) throw std::runtime_error("An Ogre Root already exists");
        try
        {
            const auto cookie = Ogre::generateAbiCookie();
            m_Root = MakeUnique<Ogre::Root>(&cookie, "", "", "ogre.log", "plagc");
            m_VulkanPlugin = MakeUnique<Ogre::VulkanPlugin>();
            m_Root->installPlugin(m_VulkanPlugin.get(), nullptr);
            auto* rs = m_Root->getRenderSystemByName("Vulkan Rendering Subsystem");
            if (!rs) throw std::runtime_error("Vulkan RenderSystem is unavailable");
            m_Root->setRenderSystem(rs);
            m_Root->initialise(false);
            InitWindow(window);
        }
        catch (...) { Shutdown(); throw; }
    }

    void OgreRendererBackend::InitWindow(Window* window)
    {
#ifdef _WIN32
        auto* nativeWindow = dynamic_cast<WindowsWindow*>(window);
        if (!nativeWindow || !nativeWindow->GetNativeWindow()) throw std::runtime_error("Expected a valid GLFW WindowsWindow");

        HWND hwnd = glfwGetWin32Window(nativeWindow->GetNativeWindow());
        if (!hwnd) throw std::runtime_error("Unable to obtain native Win32 window handle");

        const auto* data = nativeWindow->GetWindowsWindowData();
        if (!data) throw std::runtime_error("WindowsWindow data is unavailable");

        Ogre::NameValuePairList params;
        params["externalWindowHandle"] = std::to_string(reinterpret_cast<std::uintptr_t>(hwnd));
        params["vsync"] = data->Vsync ? "true" : "false";
        m_RenderWindow = m_Root->createRenderWindow(data->Name, data->Width, data->Height, data->Fullscreen, &params);
        if (!m_RenderWindow) throw std::runtime_error("Failed to create Ogre render window");
        if (m_RenderWindow->getVSync() != data->Vsync) SetVSync(data->Vsync);
#else
        throw std::runtime_error("External GLFW window integration is currently implemented only for Windows");
#endif
    }

    OgreRendererBackend::~OgreRendererBackend() { Shutdown(); }
    void OgreRendererBackend::Shutdown()
    {
        if (m_RenderWindow)
        {
            m_Root->getRenderSystem()->destroyRenderWindow(m_RenderWindow);
            m_RenderWindow = nullptr;
        }
        m_Root.reset();
        m_VulkanPlugin.reset();
    }
    GraphicsDeviceInfo OgreRendererBackend::GetDeviceInfo() const
    {
        auto* rs = m_Root->getRenderSystem();
        auto* caps = rs->getCapabilities();
        return {rs->getName(), caps->getDeviceName(), caps->getMaximumResolution2D(), caps->getMaximumResolutionCubemap(), caps->getNumMultiRenderTargets()};
    }
    void OgreRendererBackend::RenderFrame()
    {
        if (!m_Root->renderOneFrame()) throw std::runtime_error("Ogre renderOneFrame failed");
    }

    void OgreRendererBackend::OnWindowResize()
    { 
        m_RenderWindow->windowMovedOrResized();
    }

    void OgreRendererBackend::SetVSync(bool enabled) { m_RenderWindow->setVSync(enabled, 1); }
    bool OgreRendererBackend::GetVSync() const { return m_RenderWindow->getVSync(); }
    void OgreRendererBackend::SetResolution(std::uint32_t width, std::uint32_t height)
    {
        if (!width || !height) throw std::invalid_argument("Invalid resolution");
        m_RenderWindow->requestResolution(width, height);
    }
    void OgreRendererBackend::SetFullscreen(bool enabled, std::uint32_t width, std::uint32_t height)
    {
        if (!width || !height) throw std::invalid_argument("Invalid resolution");
        m_RenderWindow->requestFullscreenSwitch(enabled, false, 0, width, height, 0, 1);
    }
}
