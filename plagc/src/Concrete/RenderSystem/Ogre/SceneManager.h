#pragma once
#include "Contracts/RenderSystem/SceneManager.h"

#include <string>
#include <unordered_map>

namespace Ogre
{
    class Camera;
    class Item;
    class Light;
    class SceneManager;
    class SceneNode;
}

namespace plagc
{
    class OgreMaterialSystem;
    class OgreGlobalIlluminationSystem;
    class OgreReflectionSystem;
    class OgreRenderer;
    class OgreCompositorSystem;

    class OgreSceneManager final : public SceneManager
    {
    public:
        OgreSceneManager(const std::string& name, MaterialSystem& materials, std::size_t workerThreads);
        ~OgreSceneManager() override;

        Camera* CreateCamera(SceneCameraHandle handle, const std::string& name, SceneNodeHandle parent = InvalidSceneNode) override;
        Camera* GetCamera(const std::string& name) const override;
        void DestroyCamera(const std::string& name) override;
        Camera* GetCamera(SceneCameraHandle handle) const override;
        void DestroyCamera(SceneCameraHandle handle) override;

        DirectionalLight* CreateDirectionalLight(SceneLightHandle handle, const std::string& name, SceneNodeHandle parent = InvalidSceneNode) override;
        PointLight* CreatePointLight(SceneLightHandle handle, const std::string& name, SceneNodeHandle parent = InvalidSceneNode) override;
        SpotLight* CreateSpotLight(SceneLightHandle handle, const std::string& name, SceneNodeHandle parent = InvalidSceneNode) override;
        AreaLight* CreateAreaLight(SceneLightHandle handle, const std::string& name, SceneNodeHandle parent = InvalidSceneNode) override;
        Light* GetLight(const std::string& name) const override;
        DirectionalLight* GetDirectionalLight(const std::string& name) const override;
        PointLight* GetPointLight(const std::string& name) const override;
        SpotLight* GetSpotLight(const std::string& name) const override;
        void DestroyLight(const std::string& name) override;
        Light* GetLight(SceneLightHandle handle) const override;
        void DestroyLight(SceneLightHandle handle) override;

        GlobalIlluminationSystem& GetGlobalIlluminationSystem() override;
        ReflectionSystem& GetReflectionSystem() override;

        void SetForwardLighting(const ForwardLightingSettings& settings) override;
        ForwardLightingSettings GetForwardLighting() const override { return m_ForwardLighting; }
        void SetAmbientLight(const AmbientLightProperties& properties) override;
        AmbientLightProperties GetAmbientLight() const override;

        SceneNode* CreateNode(SceneNodeHandle handle, const std::string& name, SceneNodeHandle parent = InvalidSceneNode) override;
        SceneNodeHandle GetNode(const std::string& name) const override;
        SceneNode* GetNode(SceneNodeHandle handle) const override;
        void DestroyNode(SceneNodeHandle node) override;

        Item* CreateItem(SceneItemHandle handle, const std::string& name, Mesh& mesh) override;
        SceneItemHandle GetItem(const std::string& name) const override;
        Item* GetItem(SceneItemHandle handle) const override;
        void DestroyItem(SceneItemHandle item) override;

        // Backend-only: OgreRenderer needs the native scene manager for compositor workspaces.
        Ogre::SceneManager* GetOgreSceneManager() const { return m_SceneManager; }
        OgreMaterialSystem* GetOgreMaterialSystem() const { return m_Materials; }

    private:
        friend class OgreGlobalIlluminationSystem;
        friend class OgreReflectionSystem;
        friend class OgreMaterialSystem;
        friend class OgreRenderer;
        friend class OgreCompositorSystem;
        bool m_RendererOwned = false;
        OgreRenderer* m_ActiveRenderer = nullptr;

        struct CameraRecord
        {
            std::string Name;
            Owner<Camera> Wrapper;
            Ogre::Camera* Native = nullptr;
        };

        struct LightRecord
        {
            std::string Name;
            Owner<Light> Wrapper;
            Ogre::Light* Native = nullptr;
            Ogre::SceneNode* TransformNode = nullptr;
        };

        struct NodeRecord
        {
            std::string Name;
            Owner<SceneNode> Wrapper;
            Ogre::SceneNode* Native = nullptr;
        };

        struct ItemRecord
        {
            std::string Name;
            Owner<Item> Wrapper;
            Ogre::Item* Native = nullptr;
        };

        Light* CreateLight(SceneLightHandle handle, const std::string& name, SceneNodeHandle parent, LightType type);
        Ogre::SceneNode* RequireNode(SceneNodeHandle handle) const;
        Ogre::Item* RequireItem(SceneItemHandle handle) const;

        Owner<OgreGlobalIlluminationSystem> m_GI;
        Owner<OgreReflectionSystem> m_Reflections;
        ForwardLightingSettings m_ForwardLighting{ForwardLightingMode::Disabled};
        float m_DefaultShadowExtrusion = 0.f;
        Ogre::SceneManager* m_SceneManager = nullptr;
        OgreMaterialSystem* m_Materials = nullptr; // Non-owning; must outlive this scene.
        std::unordered_map<SceneCameraHandle, CameraRecord> m_Cameras;
        std::unordered_map<SceneLightHandle, LightRecord> m_Lights;
        std::unordered_map<SceneNodeHandle, NodeRecord> m_Nodes;
        std::unordered_map<SceneItemHandle, ItemRecord> m_Items;
        std::unordered_map<std::string, SceneNodeHandle> m_NodesByName;
        std::unordered_map<std::string, SceneItemHandle> m_ItemsByName;
    };
}
