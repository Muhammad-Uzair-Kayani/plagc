#include "pch.h"
#include "OgreRenderer.h"
#include "OgreOverlay.h"
#include "RendererBackend.h"
#include "CompositorSystem.h"
#include "CommandSystem/CommandAllocator.h"
#include "Concrete/RenderSystem/Ogre/SceneManager.h"
#include "Concrete/RenderSystem/Ogre/Camera.h"
#include "Concrete/RenderSystem/Ogre/MaterialSystem.h"
#include "Core/Config.h"
#include "Core/Core.h"
#include "CommandSystem/Command.h"
#include "Contracts/RenderSystem/ResourceManager.h"
#include <memory>
#include <algorithm>

#include <OgreCamera.h>
#include <stdexcept>

namespace plagc
{
    OgreRenderer::OgreRenderer(Window* window, RenderFrame* frame) : p_RenderFrame(frame)
    {
        try
        {
            m_Backend = MakeUnique<OgreRendererBackend>(GET_RENDERING_API(), window);
            (void)ResourceManager::Get();
            m_CompositorSystem = MakeUnique<OgreCompositorSystem>(*m_Backend);
        }
        catch (...) { Shutdown(); throw; }
    }
    RendererBackend& OgreRenderer::GetBackend() { return *m_Backend; }
    CompositorSystem& OgreRenderer::GetCompositorSystem() { return *m_CompositorSystem; }

    void OgreRenderer::InitializeMaterialSystem(const std::string& hlmsPath)
    {
        if (!m_Backend) throw std::logic_error("Renderer is not initialized");
        if (m_MaterialSystem) throw std::logic_error("Material system is already initialized");
        if (m_ActiveScene) throw std::logic_error("Clear the external scene before initializing materials");
        m_MaterialSystem = CreateMaterialSystem(hlmsPath);
    }

    MaterialSystem& OgreRenderer::GetMaterialSystem()
    {
        if (!m_MaterialSystem) throw std::logic_error("Render material system is not initialized");
        return *m_MaterialSystem;
    }

    void OgreRenderer::CreateScene(SceneHandle handle, const std::string& name, std::size_t workerThreads)
    {
        if (name.empty() || handle == InvalidScene)
            throw std::invalid_argument("Invalid scene name or handle");
        auto it = std::find_if(m_Scenes.begin(), m_Scenes.end(), [handle](const SceneRecord& record) { return record.Handle == handle; });
        if (it != m_Scenes.end())
        {
            if (it->Name != name) throw std::runtime_error("Scene handle collision");
            throw std::runtime_error("Scene already exists: " + name);
        }
        for (const auto& record : m_Scenes) if (record.Name == name) throw std::runtime_error("Scene already exists: " + name);
        auto scene = CreateSceneManager(name, GetMaterialSystem(), workerThreads);
        m_Scenes.push_back(SceneRecord{handle, name, std::move(scene)});
        auto* native = static_cast<OgreSceneManager*>(m_Scenes.back().Manager.get());
        native->m_ActiveRenderer = this;
        native->m_RendererOwned = true;
    }

    SceneManager& OgreRenderer::GetSceneManager(SceneHandle handle)
    {
        auto it = std::find_if(m_Scenes.begin(), m_Scenes.end(), [handle](const SceneRecord& record) { return record.Handle == handle; });
        if (it == m_Scenes.end()) throw std::invalid_argument("Unknown scene handle");
        return *it->Manager;
    }

    void OgreRenderer::DestroyScene(SceneHandle handle)
    {
        auto it = std::find_if(m_Scenes.begin(), m_Scenes.end(), [handle](const SceneRecord& record) { return record.Handle == handle; });
        if (it == m_Scenes.end()) throw std::invalid_argument("Unknown scene handle");
        if (m_CompositorSystem->HasScene(static_cast<OgreSceneManager&>(*it->Manager), true)) throw std::logic_error("Scene is referenced by a workspace");
        if (m_ActiveSceneHandle == handle) ClearScene();
        m_Scenes.erase(it);
    }

    void OgreRenderer::SetActiveScene(SceneHandle handle)
    {
        (void)GetSceneManager(handle);
        if (m_ActiveSceneHandle == handle) return;
        ClearScene();
        m_ActiveSceneHandle = handle;
    }

    void OgreRenderer::SetActiveScene(SceneHandle handle, const std::string& cameraName, const WorkspaceConfig& config)
    {
        auto& scene = GetSceneManager(handle);
        Camera* camera = scene.GetCamera(cameraName);
        if (!camera) throw std::invalid_argument("Unknown camera: " + cameraName);
        SetScene(scene, *camera, config);
    }

    void OgreRenderer::SetScene(const std::string& cameraName, const WorkspaceConfig& config)
    {
        SetActiveScene(m_ActiveSceneHandle, cameraName, config);
    }

    void OgreRenderer::SetScene(SceneManager& scene, Camera& camera)
    {
        SetScene(scene, camera, WorkspaceConfig{});
    }

    void OgreRenderer::SetScene(SceneManager& scene, Camera& camera, const WorkspaceConfig& config)
    {
        auto it = std::find_if(m_Scenes.begin(), m_Scenes.end(), [&scene](const SceneRecord& record) { return record.Manager.get() == &scene; });
        if (m_MaterialSystem && it == m_Scenes.end())
            throw std::invalid_argument("Use a renderer-owned scene with the render context");
        const SceneHandle handle = it == m_Scenes.end() ? InvalidScene : it->Handle;
        auto* ogreScene = dynamic_cast<OgreSceneManager*>(&scene);
        auto* ogreCamera = dynamic_cast<OgreCamera*>(&camera);
        if (!ogreScene || !ogreCamera) throw std::invalid_argument("OgreRenderer requires Ogre scene and camera implementations");

        Ogre::SceneManager* nativeScene = ogreScene->GetOgreSceneManager();
        Ogre::Camera* nativeCamera = ogreCamera->GetOgreCamera();
        if (!nativeScene || !nativeCamera || nativeCamera->getSceneManager() != nativeScene)
            throw std::invalid_argument("Camera must belong to the supplied SceneManager");

        m_CompositorSystem->SetLegacyScene(scene, camera, config);
        if (m_ActiveScene && m_ActiveScene != ogreScene && m_ActiveSceneHandle == InvalidScene) m_ActiveScene->m_ActiveRenderer = nullptr;
        m_ActiveScene = ogreScene;
        m_ActiveSceneHandle = handle;
        m_ActiveCamera = nativeCamera;
        ogreScene->m_ActiveRenderer = this;
    }

    void OgreRenderer::ClearScene()
    {
        if (m_CompositorSystem) m_CompositorSystem->ClearLegacyScene();
        if (m_ActiveScene && m_ActiveSceneHandle == InvalidScene) m_ActiveScene->m_ActiveRenderer = nullptr;
        m_ActiveScene = nullptr;
        m_ActiveSceneHandle = InvalidScene;
        m_ActiveCamera = nullptr;
    }
    void OgreRenderer::OnWindowResize() { m_Backend->OnWindowResize(); }

    void OgreRenderer::BeforeDestroyLight(const OgreSceneManager& scene,SceneLightHandle light)
    {
        if (m_CompositorSystem && m_CompositorSystem->HasStaticShadowLight(scene,light))
            throw std::logic_error("Clear static shadow bindings before destroying light");
    }
    void OgreRenderer::BeforeDestroyCamera(Ogre::Camera* camera)
    {
        if (m_CompositorSystem && m_CompositorSystem->HasCamera(camera,true)) throw std::logic_error("Camera is referenced by a workspace");
        if (m_ActiveCamera == camera) ClearScene();
    }

    void OgreRenderer::ExecuteCommands()
    {
        RenderContext context(*this);
        Command* command = nullptr;
        while (p_RenderFrame->PopCommand(command))
        {
            auto deleter = [](Command* ptr) noexcept { CommandAllocator::Get().DeAllocate(ptr); };
            std::unique_ptr<Command, decltype(deleter)> guard(command, deleter);
            try { command->Execute(context); }
            catch (const std::exception& e) { CORE_ERROR("Render command failed: {}", e.what()); }
            catch (...) { CORE_ERROR("Render command failed with an unknown exception"); }
        }
    }

    void OgreRenderer::StageOverlay(OverlayFrame&& frame)
    {
        m_PendingOverlay.emplace(std::move(frame));
    }

    void OgreRenderer::OnUpdate()
    {
        ExecuteCommands();
        m_CompositorSystem->ValidateEnabledWorkspaces();
        if (m_MaterialSystem) m_CompositorSystem->PrepareReflectionFrame(static_cast<OgreMaterialSystem&>(*m_MaterialSystem));
        auto overlay = std::exchange(m_PendingOverlay, std::nullopt);
        if (!m_CompositorSystem->HasEnabledWorkspaces()) return;
        if (overlay && overlay->atlas && m_MaterialSystem)
        {
            if (!m_Overlay) m_Overlay = MakeUnique<OgreOverlay>(*m_Backend);
            m_Overlay->Update(*overlay, m_CompositorSystem->GetWindowWorkspaceRevision());
        }
        else if (m_Overlay) m_Overlay->Hide();
        try { m_Backend->RenderFrame(); }
        catch (...) { m_CompositorSystem->FinishFrame(); throw; }
    }

    OgreRenderer::~OgreRenderer()
    {
        Shutdown();
    }

    void OgreRenderer::Shutdown()
    {
        if (!m_Backend) return;
        // No producers may be active during backend shutdown. Do not execute
        // discarded commands during teardown.
        Command* command = nullptr;
        while (p_RenderFrame->PopCommand(command)) CommandAllocator::Get().DeAllocate(command);
        m_Overlay.reset();
        ClearScene();
        if (m_CompositorSystem) m_CompositorSystem->Clear();
        for (auto& scene : m_Scenes) static_cast<OgreSceneManager*>(scene.Manager.get())->m_ActiveRenderer = nullptr;
        m_Scenes.clear();
        m_CompositorSystem.reset();
        m_MaterialSystem.reset();
        ResourceManager::Shutdown();
        m_Backend.reset();
    }
}
