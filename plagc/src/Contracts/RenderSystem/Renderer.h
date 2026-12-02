#pragma once
#include "Core/Core.h"
#include "Contracts/Platforms/Window.h"
#include "Contracts/RenderSystem/WorkspaceConfig.h"
#include "PingPong/RenderFrame.h"
#include "AssetManager/SceneHandle.h"

#include <cstddef>
#include <string>

namespace plagc
{
    class Camera;
    struct OverlayFrame;
    class SceneManager;
    class MaterialSystem;
    class RendererBackend;
    class CompositorSystem;

    class Renderer
    {
    public:
        virtual ~Renderer() = default;

        // Renderer-owning thread only; producers submit commands instead.
        virtual void StageOverlay(OverlayFrame&& frame) = 0;
        virtual void InitializeMaterialSystem(const std::string& hlmsPath) = 0;
        virtual void CreateScene(SceneHandle handle, const std::string& name, std::size_t workerThreads = 0) = 0;
        virtual void DestroyScene(SceneHandle handle) = 0;
        // Selection alone does not create a camera or a compositor workspace.
        virtual void SetActiveScene(SceneHandle handle) = 0;
        virtual void SetActiveScene(SceneHandle handle, const std::string& cameraName, const WorkspaceConfig& config = {}) = 0;
        virtual SceneHandle GetActiveScene() const noexcept = 0;
        virtual SceneManager& GetSceneManager(SceneHandle handle) = 0;
        virtual MaterialSystem& GetMaterialSystem() = 0;
        virtual RendererBackend& GetBackend() = 0;
        virtual CompositorSystem& GetCompositorSystem() = 0;
        // Bind a camera in the currently selected scene.
        virtual void SetScene(const std::string& cameraName, const WorkspaceConfig& config = {}) = 0;
        virtual void SetScene(SceneManager& scene, Camera& camera) = 0;
        virtual void SetScene(SceneManager& scene, Camera& camera, const WorkspaceConfig& config) = 0;
        virtual void ClearScene() = 0;
        virtual void OnWindowResize() = 0;
        virtual void OnUpdate() = 0;

    protected:
        Renderer() = default;
    };

    class RendererBuilder
    {
    public:
        RendererBuilder& WindowHandle(Window* window) { r_Window = window; return *this; }
        RendererBuilder& ReadIndex(RenderFrame* frame) { r_RenderFrame = frame; return *this; }
        Owner<Renderer> Build();

    private:
        Owner<Renderer> BuildRenderer();
        Window* r_Window = nullptr;
        RenderFrame* r_RenderFrame = nullptr;
    };
}
