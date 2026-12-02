#pragma once
#include "SceneHandle.h"
#include "ResourceHandle.h"
#include "MaterialHandle.h"
#include "AssetState.h"
#include "Contracts/RenderSystem/SceneManager.h"
#include "Contracts/RenderSystem/WorkspaceConfig.h"
#include "PingPong/RenderFrame.h"
#include "CommandSystem/CommandAllocator.h"

#include <mutex>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>

namespace plagc
{
    struct SceneMeshHandles
    {
        SceneNodeHandle Node = InvalidSceneNode;
        SceneItemHandle Item = InvalidSceneItem;
    };

    class SceneFactory
    {
    public:
        ~SceneFactory() = default;
        SceneFactory(const SceneFactory&) = delete;
        SceneFactory& operator=(const SceneFactory&) = delete;

        static SceneFactory& Get();
        void Initialize(RenderFrame& writeFrame);
        void Shutdown() noexcept;
        void SetWriteFrame(RenderFrame& writeFrame) { m_WriteFrame = &writeFrame; }

        SceneHandle CreateScene(const std::string& name, std::size_t workerThreads = 0);
        void DestroyScene(SceneHandle scene);
        void SetActiveScene(SceneHandle scene);
        void SetActiveScene(SceneHandle scene, const std::string& cameraName, const WorkspaceConfig& config = {});
        AssetState GetSceneState(SceneHandle scene) const;

        SceneNodeHandle CreateNode(SceneHandle scene, const std::string& name, SceneNodeHandle parent = InvalidSceneNode);
        SceneItemHandle CreateItem(SceneHandle scene, const std::string& name, ResourceHandle mesh, SceneNodeHandle node = InvalidSceneNode, MaterialHandle material = InvalidMaterial, bool castShadows = true);
        // One command for the node and item used by a mesh entity.
        SceneMeshHandles CreateMeshItem(SceneHandle scene, const std::string& name, ResourceHandle mesh, MaterialHandle material, bool castShadows = true);
        SceneCameraHandle CreateCamera(SceneHandle scene, const std::string& name, float fovYDegrees = 60.0f, float nearClip = 0.1f, float farClip = 1000.0f);
        SceneLightHandle CreatePointLight(SceneHandle scene, const std::string& name, const LightColor& color, float power, float range);
        SceneLightHandle CreateDirectionalLight(SceneHandle scene, const std::string& name, const LightColor& color, float power);
        SceneLightHandle CreateSpotLight(SceneHandle scene, const std::string& name, const LightColor& color, float power, float range);

        SceneItemHandle AttachMeshComponent(SceneHandle scene, SceneNodeHandle& node, const std::string& name, ResourceHandle mesh, MaterialHandle material, bool shadows);
        SceneCameraHandle AttachCameraComponent(SceneHandle scene, SceneNodeHandle& node, const std::string& name, float fov, float nearClip, float farClip);
        SceneLightHandle AttachLightComponent(SceneHandle scene, SceneNodeHandle& node, const std::string& name, LightType type, const LightColor& color, float power, float range);

        void DestroyNode(SceneHandle scene, SceneNodeHandle node);
        void DestroyItem(SceneHandle scene, SceneItemHandle item);
        void DestroyMesh(SceneHandle scene, SceneItemHandle item, SceneNodeHandle node);
        void DestroyCamera(SceneHandle scene, SceneCameraHandle camera);
        void DestroyLight(SceneHandle scene, SceneLightHandle light);

        void SetNodeTransform(SceneHandle scene, SceneNodeHandle node, const SceneVector3& position, const SceneVector3& scale, float w, float x, float y, float z);
        void SetCameraTransform(SceneHandle scene, SceneCameraHandle camera, const CameraVector3& position, const CameraVector3& direction);
        void SetLightTransform(SceneHandle scene, SceneLightHandle light, const LightVector3& position, const LightVector3& direction);
        void SetMaterial(SceneHandle scene, SceneItemHandle item, MaterialHandle material);
        void SetMaterial(SceneHandle scene, SceneItemHandle item, PBSMaterialHandle material) { SetMaterial(scene,item,material.AsMaterial()); }
        void SetMaterial(SceneHandle scene, SceneItemHandle item, UnlitMaterialHandle material) { SetMaterial(scene,item,material.AsMaterial()); }
        AssetStateRef SetSubMaterial(SceneHandle scene, SceneItemHandle item, std::size_t index, MaterialHandle material);
        AssetStateRef SetItemCastShadows(SceneHandle scene, SceneItemHandle item, bool enabled);
        AssetStateRef SetItemVisible(SceneHandle scene, SceneItemHandle item, bool visible);
        AssetStateRef SetItemVisibilityFlags(SceneHandle scene, SceneItemHandle item, std::uint32_t flags);
        AssetStateRef SetItemLightMask(SceneHandle scene, SceneItemHandle item, std::uint32_t mask);
        AssetStateRef SetItemRenderQueueGroup(SceneHandle scene, SceneItemHandle item, std::uint8_t group);
        AssetStateRef SetItemRenderQueueSubGroup(SceneHandle scene, SceneItemHandle item, std::uint8_t group);
        AssetStateRef SetItemRenderingDistance(SceneHandle scene, SceneItemHandle item, float distance);
        SceneItemHandle CreateItem(SceneHandle scene, const std::string& name, MeshHandle mesh, SceneNodeHandle node = InvalidSceneNode, MaterialHandle material = InvalidMaterial, bool castShadows = true)
        { return CreateItem(scene,name,mesh.AsResource(),node,material,castShadows); }

        void AttachItem(SceneHandle scene, SceneNodeHandle node, SceneItemHandle item);
        void DetachItem(SceneHandle scene, SceneNodeHandle node, SceneItemHandle item);
        AssetState GetNodeState(SceneHandle scene, SceneNodeHandle node) const;
        AssetState GetItemState(SceneHandle scene, SceneItemHandle item) const;
        AssetState GetCameraState(SceneHandle scene, SceneCameraHandle camera) const;
        AssetState GetLightState(SceneHandle scene, SceneLightHandle light) const;
        void SetActiveScene(SceneHandle scene, SceneCameraHandle camera, const WorkspaceConfig& config = {});

    private:
        friend class CameraFactory;
        friend class DirectionalLightFactory;
        friend class PointLightFactory;
        friend class SpotLightFactory;
        friend class AreaLightFactory;
        SceneLightHandle CreateLightRequest(SceneHandle scene, const std::string& name, LightType type, const LightColor& color, float power, float range);
        AssetStateRef ConfigureItem(SceneHandle scene, SceneItemHandle item, std::function<void(Item&,RenderContext&)> fn);
        AssetStateRef ConfigureCamera(SceneHandle scene, SceneCameraHandle camera, std::function<void(Camera&)> fn);
        AssetStateRef ConfigureLight(SceneHandle scene, SceneLightHandle light, LightType type, std::function<void(Light&)> fn);
        void DestroyTypedLight(SceneHandle scene, SceneLightHandle light, LightType type);
        AssetState GetTypedLightState(SceneHandle scene, SceneLightHandle light, LightType type) const;
        SceneFactory() = default;
        template<typename T, typename... Args>
        void SubmitCommand(Args&&... args);
        void RequireScene(SceneHandle scene) const; // caller holds m_SceneMutex

        RenderFrame* m_WriteFrame = nullptr;
        mutable std::mutex m_SceneMutex;
        struct ObjectRequest
        {
            std::string Name;
            AssetStateRef State;
            AssetStateRef Release;
            std::optional<LightType> Type;
        };
        using ObjectRequests = std::unordered_map<std::uint64_t, ObjectRequest>;
        static AssetState ObjectState(const ObjectRequest& record);
        static ObjectRequest& RequireObject(ObjectRequests& records, std::uint64_t handle);
        template<typename H> static ObjectRequest& RequireObject(ObjectRequests& records, H handle) { return RequireObject(records,handle.Value); }
        static void RequireAvailable(const ObjectRequest& record);
        static ObjectRequest& ReserveObject(ObjectRequests& records, std::uint64_t handle, const std::string& name);
        template<typename H> static ObjectRequest& ReserveObject(ObjectRequests& records, H handle, const std::string& name) { return ReserveObject(records,handle.Value,name); }
        static AssetStateRef ReserveRelease(ObjectRequest& record);
        struct SceneRequest
        {
            std::string Name;
            std::size_t WorkerThreads;
            AssetStateRef State;
            ObjectRequests Nodes, Items, Cameras, Lights;
        };
        template<class H, class F>
        H AttachComponent(SceneHandle scene, SceneNodeHandle& node, const std::string& name,
            ObjectRequests SceneRequest::* objects, std::optional<LightType> type, F submit);
        AssetState GetObjectState(SceneHandle scene, std::uint64_t handle, ObjectRequests SceneRequest::* records) const;
        template<typename H> AssetState GetObjectState(SceneHandle scene, H handle, ObjectRequests SceneRequest::* records) const { return GetObjectState(scene,handle.Value,records); }
        std::unordered_map<SceneHandle, SceneRequest> m_RequestedScenes;
    };
}
