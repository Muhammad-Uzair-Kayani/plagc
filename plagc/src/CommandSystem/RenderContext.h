#pragma once
#include "AssetManager/SceneHandle.h"

namespace plagc
{
    class Renderer;
    struct OverlayFrame;
    class SceneManager;
    class MaterialSystem;
    class CompositorSystem;
    class RendererBackend;
    struct WorkspaceConfig;

    // Non-owning renderer-side view. Resolve managers on demand, not at frame start.
    class RenderContext final
    {
    public:
        explicit RenderContext(Renderer& renderer) noexcept : m_Renderer(renderer) {}

        SceneManager& GetSceneManager() const;
        SceneManager& GetSceneManager(SceneHandle handle) const;
        MaterialSystem& GetMaterialSystem() const;
        CompositorSystem& GetCompositorSystem() const;
        RendererBackend& GetBackend() const;
        SceneHandle GetActiveScene() const noexcept;
        void StageOverlay(OverlayFrame&& frame);
        void InitializeMaterialSystem(const std::string& hlmsPath);
        void CreateScene(SceneHandle handle, const std::string& name, std::size_t workerThreads = 0);
        void DestroyScene(SceneHandle handle);
        void SetActiveScene(SceneHandle handle);
        void SetActiveScene(SceneHandle handle, const std::string& cameraName, const WorkspaceConfig& config);
        void SetActiveScene(SceneHandle handle, SceneCameraHandle camera, const WorkspaceConfig& config);

    private:
        Renderer& m_Renderer;
    };
}
