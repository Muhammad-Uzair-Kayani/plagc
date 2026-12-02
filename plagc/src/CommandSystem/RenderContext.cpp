#include "pch.h"
#include "RenderContext.h"
#include "Contracts/RenderSystem/Renderer.h"
#include "Contracts/RenderSystem/SceneManager.h"
#include <stdexcept>

namespace plagc
{
    SceneManager& RenderContext::GetSceneManager() const { return GetSceneManager(GetActiveScene()); }
    SceneManager& RenderContext::GetSceneManager(SceneHandle handle) const { return m_Renderer.GetSceneManager(handle); }
    MaterialSystem& RenderContext::GetMaterialSystem() const { return m_Renderer.GetMaterialSystem(); }
    CompositorSystem& RenderContext::GetCompositorSystem() const { return m_Renderer.GetCompositorSystem(); }
    RendererBackend& RenderContext::GetBackend() const { return m_Renderer.GetBackend(); }
    SceneHandle RenderContext::GetActiveScene() const noexcept { return m_Renderer.GetActiveScene(); }
    void RenderContext::StageOverlay(OverlayFrame&& frame) { m_Renderer.StageOverlay(std::move(frame)); }
    void RenderContext::InitializeMaterialSystem(const std::string& hlmsPath) { m_Renderer.InitializeMaterialSystem(hlmsPath); }
    void RenderContext::CreateScene(SceneHandle handle, const std::string& name, std::size_t workerThreads)
    { m_Renderer.CreateScene(handle, name, workerThreads); }
    void RenderContext::DestroyScene(SceneHandle handle) { m_Renderer.DestroyScene(handle); }
    void RenderContext::SetActiveScene(SceneHandle handle) { m_Renderer.SetActiveScene(handle); }
    void RenderContext::SetActiveScene(SceneHandle handle, const std::string& cameraName, const WorkspaceConfig& config)
    { m_Renderer.SetActiveScene(handle, cameraName, config); }
    void RenderContext::SetActiveScene(SceneHandle handle, SceneCameraHandle camera, const WorkspaceConfig& config)
    {
        auto& scene = GetSceneManager(handle);
        auto* object = scene.GetCamera(camera);
        if (!object) throw std::runtime_error("Invalid camera handle");
        m_Renderer.SetScene(scene, *object, config);
    }
}
