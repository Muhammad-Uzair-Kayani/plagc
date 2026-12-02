#pragma once
#include "Core/Core.h"
#include "ForwardLighting.h"
#include "GlobalIlluminationSystem.h"
#include "ReflectionSystem.h"
#include "AssetManager/SceneHandle.h"
#include "Contracts/RenderSystem/Camera.h"
#include "Contracts/RenderSystem/SceneNode.h"
#include "Contracts/RenderSystem/Item.h"
#include "Contracts/RenderSystem/Light.h"
#include "Contracts/RenderSystem/ResourceManager.h"
#include "Contracts/RenderSystem/MaterialSystem.h"

#include <cstddef>
#include <cstdint>
#include <string>

namespace plagc
{
    struct AmbientLightProperties
    {
        LightColor UpperColor{ 0.0f, 0.0f, 0.0f };
        LightColor LowerColor{ 0.0f, 0.0f, 0.0f };
        LightVector3 HemisphereDirection{ 0.0f, 1.0f, 0.0f };
        float EnvironmentScale = 1.0f;
    };

    class SceneManager
    {
    public:
        virtual ~SceneManager() = default;

        virtual Camera* CreateCamera(SceneCameraHandle handle, const std::string& name, SceneNodeHandle parent = InvalidSceneNode) = 0;
        virtual Camera* GetCamera(const std::string& name) const = 0;
        virtual void DestroyCamera(const std::string& name) = 0;
        virtual Camera* GetCamera(SceneCameraHandle handle) const = 0;
        virtual void DestroyCamera(SceneCameraHandle handle) = 0;

        virtual DirectionalLight* CreateDirectionalLight(SceneLightHandle handle, const std::string& name, SceneNodeHandle parent = InvalidSceneNode) = 0;
        virtual PointLight* CreatePointLight(SceneLightHandle handle, const std::string& name, SceneNodeHandle parent = InvalidSceneNode) = 0;
        virtual SpotLight* CreateSpotLight(SceneLightHandle handle, const std::string& name, SceneNodeHandle parent = InvalidSceneNode) = 0;
        virtual AreaLight* CreateAreaLight(SceneLightHandle handle, const std::string& name, SceneNodeHandle parent = InvalidSceneNode) = 0;
        virtual Light* GetLight(const std::string& name) const = 0;
        virtual DirectionalLight* GetDirectionalLight(const std::string& name) const = 0;
        virtual PointLight* GetPointLight(const std::string& name) const = 0;
        virtual SpotLight* GetSpotLight(const std::string& name) const = 0;
        virtual void DestroyLight(const std::string& name) = 0;
        virtual Light* GetLight(SceneLightHandle handle) const = 0;
        virtual void DestroyLight(SceneLightHandle handle) = 0;

        virtual GlobalIlluminationSystem& GetGlobalIlluminationSystem() = 0;
        virtual ReflectionSystem& GetReflectionSystem() = 0;

        virtual void SetForwardLighting(const ForwardLightingSettings& settings) = 0;
        virtual ForwardLightingSettings GetForwardLighting() const = 0;
        virtual void SetAmbientLight(const AmbientLightProperties& properties) = 0;
        virtual AmbientLightProperties GetAmbientLight() const = 0;

        virtual SceneNode* CreateNode(SceneNodeHandle handle, const std::string& name, SceneNodeHandle parent = InvalidSceneNode) = 0;
        virtual SceneNodeHandle GetNode(const std::string& name) const = 0;
        virtual SceneNode* GetNode(SceneNodeHandle handle) const = 0;
        virtual void DestroyNode(SceneNodeHandle node) = 0;

        virtual Item* CreateItem(SceneItemHandle handle, const std::string& name, Mesh& mesh) = 0;
        virtual SceneItemHandle GetItem(const std::string& name) const = 0;
        virtual Item* GetItem(SceneItemHandle handle) const = 0;
        virtual void DestroyItem(SceneItemHandle item) = 0;

    protected:
        SceneManager() = default;
    };

    Owner<SceneManager> CreateSceneManager(const std::string& name, MaterialSystem& materials, std::size_t workerThreads = 0);
}
