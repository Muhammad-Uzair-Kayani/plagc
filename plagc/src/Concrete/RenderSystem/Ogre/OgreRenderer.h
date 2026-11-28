#pragma once
#include "Contracts/RenderSystem/Renderer.h"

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
        void SetScene(const std::string& cameraName, const WorkspaceConfig& config = {}) override;
        void SetScene(SceneManager& scene, Camera& camera) override;
        void SetScene(SceneManager& scene, Camera& camera, const WorkspaceConfig& config) override;
        void ClearScene() override;
        void OnWindowResize() override;
        void OnUpdate() override;

    private:

        void ExecuteCommands();
        friend class OgreSceneManager;
        explicit OgreRenderer(Window* window, RenderFrame* frame);
        void InitWindow(Window* window);
        void CreateShadowNode(const std::string& name, const ShadowSettings& settings);
        void Shutdown();
        friend class RendererBuilder;

    private:
        // Keep the statically installed plugin alive until Root has shut down.
        Owner<Ogre::VulkanPlugin> m_VulkanPlugin;
        Owner<Ogre::Root> m_Root;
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
        Ogre::Window* m_RenderWindow = nullptr;
        Ogre::CompositorManager2* m_Compositor = nullptr;
        Ogre::CompositorWorkspace* m_Workspace = nullptr;
        OgreSceneManager* m_ActiveScene = nullptr;
        Ogre::Camera* m_ActiveCamera = nullptr;
        std::string m_WorkspaceDefinition;
        std::string m_ShadowNodeDefinition;
        std::uint64_t m_NextWorkspace = 1;
        RenderFrame* p_RenderFrame;
    };
}
