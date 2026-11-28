#pragma once
#include "SceneHandle.h"
#include "AssetState.h"
#include "Contracts/RenderSystem/SceneManager.h"
#include "Contracts/RenderSystem/WorkspaceConfig.h"
#include "PingPong/RenderFrame.h"
#include "CommandSystem/CommandAllocator.h"

#include <mutex>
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

        void DestroyNode(SceneHandle scene, SceneNodeHandle node);
        void DestroyItem(SceneHandle scene, SceneItemHandle item);
        void DestroyMesh(SceneHandle scene, SceneItemHandle item, SceneNodeHandle node);
        void DestroyCamera(SceneHandle scene, SceneCameraHandle camera);
        void DestroyLight(SceneHandle scene, SceneLightHandle light);

        void SetNodeTransform(SceneHandle scene, SceneNodeHandle node, const SceneVector3& position, const SceneVector3& scale, float w, float x, float y, float z);
        void SetCameraTransform(SceneHandle scene, SceneCameraHandle camera, const CameraVector3& position, const CameraVector3& direction);
        void SetLightTransform(SceneHandle scene, SceneLightHandle light, const LightVector3& position, const LightVector3& direction);
        void SetMaterial(SceneHandle scene, SceneItemHandle item, MaterialHandle material);
        void AttachItem(SceneHandle scene, SceneNodeHandle node, SceneItemHandle item);
        void DetachItem(SceneHandle scene, SceneNodeHandle node, SceneItemHandle item);
        AssetState GetNodeState(SceneHandle scene, SceneNodeHandle node) const;
        AssetState GetItemState(SceneHandle scene, SceneItemHandle item) const;
        AssetState GetCameraState(SceneHandle scene, SceneCameraHandle camera) const;
        AssetState GetLightState(SceneHandle scene, SceneLightHandle light) const;
        void SetActiveScene(SceneHandle scene, SceneCameraHandle camera, const WorkspaceConfig& config = {});

    private:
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
        };
        using ObjectRequests = std::unordered_map<std::uint64_t, ObjectRequest>;
        static AssetState ObjectState(const ObjectRequest& record);
        static ObjectRequest& RequireObject(ObjectRequests& records, std::uint64_t handle);
        static void RequireAvailable(const ObjectRequest& record);
        static ObjectRequest& ReserveObject(ObjectRequests& records, std::uint64_t handle, const std::string& name);
        static AssetStateRef ReserveRelease(ObjectRequest& record);
        struct SceneRequest
        {
            std::string Name;
            std::size_t WorkerThreads;
            AssetStateRef State;
            ObjectRequests Nodes, Items, Cameras, Lights;
        };
        AssetState GetObjectState(SceneHandle scene, std::uint64_t handle, ObjectRequests SceneRequest::* records) const;
        std::unordered_map<SceneHandle, SceneRequest> m_RequestedScenes;
    };
}
