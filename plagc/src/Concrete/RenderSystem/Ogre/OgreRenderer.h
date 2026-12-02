#pragma once
#include "Contracts/RenderSystem/Renderer.h"

#include "Contracts/RenderSystem/OverlayFrame.h"
#include <optional>
#include <cstdint>
#include <string>
#include <vector>

namespace Ogre
{
    class Root;
    class Camera;
    class VulkanPlugin;
    class Window;
    class CompositorManager2;
    class CompositorWorkspace;
}

namespace plagc
{
    class OgreSceneManager;
    class MaterialSystem;
    class OgreRendererBackend;
    class OgreOverlay;
    class OgreCompositorSystem;

    class OgreRenderer final : public Renderer
    {
    public:
        ~OgreRenderer() override;

        void InitializeMaterialSystem(const std::string& hlmsPath) override;
        void CreateScene(SceneHandle handle, const std::string& name, std::size_t workerThreads = 0) override;
        void DestroyScene(SceneHandle handle) override;
        void SetActiveScene(SceneHandle handle) override;
        void SetActiveScene(SceneHandle handle, const std::string& cameraName, const WorkspaceConfig& config = {}) override;

        SceneHandle GetActiveScene() const noexcept override { return m_ActiveSceneHandle; }
        SceneManager& GetSceneManager(SceneHandle handle) override;
        MaterialSystem& GetMaterialSystem() override;
        RendererBackend& GetBackend() override;
        CompositorSystem& GetCompositorSystem() override;
        
        void SetScene(const std::string& cameraName, const WorkspaceConfig& config = {}) override;
        void SetScene(SceneManager& scene, Camera& camera) override;
        void SetScene(SceneManager& scene, Camera& camera, const WorkspaceConfig& config) override;
        void ClearScene() override;
        void OnWindowResize() override;
        void OnUpdate() override;
        void StageOverlay(OverlayFrame&& frame) override;

    private:

        void ExecuteCommands();
        
        friend class OgreSceneManager;
        explicit OgreRenderer(Window* window, RenderFrame* frame);
        
        void BeforeDestroyLight(const OgreSceneManager&, SceneLightHandle);
        void BeforeDestroyCamera(Ogre::Camera* camera);
        void Shutdown();
        
        friend class RendererBuilder;

    private:
        
        // Keep the statically installed plugin alive until Root has shut down.
        Owner<OgreRendererBackend> m_Backend;
        Owner<OgreCompositorSystem> m_CompositorSystem;
        Owner<OgreOverlay> m_Overlay;
        std::optional<OverlayFrame> m_PendingOverlay;
        
        // Scene depends on materials; both must die before Ogre Root.
        Owner<MaterialSystem> m_MaterialSystem;
        struct SceneRecord
        {
            SceneHandle Handle;
            std::string Name;
            Owner<SceneManager> Manager;
        };

        std::vector<SceneRecord> m_Scenes;
        SceneHandle m_ActiveSceneHandle = InvalidScene;
        OgreSceneManager* m_ActiveScene = nullptr;
        Ogre::Camera* m_ActiveCamera = nullptr;
        RenderFrame* p_RenderFrame;
    };
}
