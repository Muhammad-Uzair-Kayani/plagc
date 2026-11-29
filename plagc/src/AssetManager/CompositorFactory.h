#pragma once
#include "TypedSceneHandle.h"
#include "Contracts/RenderSystem/PipelineDefinition.h"
#include "Contracts/RenderSystem/Workspace.h"
#include "AssetManager/SceneHandle.h"
#include "AssetManager/AssetState.h"
#include <mutex>
#include <unordered_map>
#include <vector>

namespace plagc
{
    class RenderFrame;
    class CompositorFactory final
    {
    public:
        static CompositorFactory& Get();
        CompositorFactory(const CompositorFactory&) = delete;
        CompositorFactory& operator=(const CompositorFactory&) = delete;
        void Initialize(RenderFrame& frame);
        void Shutdown() noexcept;
        void SetWriteFrame(RenderFrame& frame) { m_Frame = &frame; }
        PipelineHandle CreatePipelineDefinition(const std::string& name, const PipelineConfig& config = {});
        AssetStateRef UpdatePipelineDefinition(PipelineHandle handle, const PipelineConfig& config);
        void DestroyPipelineDefinition(PipelineHandle handle);
        WorkspaceHandle CreateWorkspace(PipelineHandle pipeline, SceneHandle scene, SceneCameraHandle camera, bool enabled = false, TextureHandle target = {}, ViewportSettings viewport = {});
        WorkspaceHandle CreateWorkspace(PipelineHandle pipeline, CameraHandle camera, bool enabled = false, TextureHandle target = {}, ViewportSettings viewport = {}) { return CreateWorkspace(pipeline,camera.GetScene(),camera.AsSceneCamera(),enabled,target,viewport); }
        WorkspaceHandle CreateWorkspaceWithOutputs(PipelineHandle,SceneHandle,SceneCameraHandle,
            TextureHandle primary,const std::vector<TextureHandle>& additional,bool enabled=false);
        void DestroyWorkspace(WorkspaceHandle handle);
        AssetState GetPipelineState(PipelineHandle handle) const;
        AssetState GetWorkspaceState(WorkspaceHandle handle) const;
        AssetStateRef SetActiveWorkspace(WorkspaceHandle handle);
        AssetStateRef SetWorkspaceEnabled(WorkspaceHandle handle, bool enabled);
        AssetStateRef SetWorkspaceOrder(const std::vector<WorkspaceHandle>&);
        AssetStateRef SetWorkspaceExternalOutputs(WorkspaceHandle,const std::vector<TextureHandle>&);
        AssetStateRef SetWorkspaceRenderTarget(WorkspaceHandle, TextureHandle target = {});
        AssetStateRef SetViewport(WorkspaceHandle, ViewportSettings);
        AssetStateRef ApplyWorkspaceSettings(WorkspaceHandle, const WorkspaceSettings&);
        AssetStateRef ResetWorkspaceSettings(WorkspaceHandle);
        AssetStateRef SetStaticShadow(WorkspaceHandle,PointLightHandle,std::uint8_t slot=0);
        AssetStateRef SetStaticShadow(WorkspaceHandle,SpotLightHandle,std::uint8_t slot=0);
        AssetStateRef ClearStaticShadow(WorkspaceHandle,LocalShadowSlot);
        AssetStateRef InvalidateShadows(WorkspaceHandle);
        AssetStateRef ResetCameraHistory(WorkspaceHandle);
        AssetStateRef SetHDRSettings(WorkspaceHandle, const HDRSettings&);
        AssetStateRef ResetHDRSettings(WorkspaceHandle);
        AssetStateRef SetSSAOSettings(WorkspaceHandle, const SSAOSettings&);
        AssetStateRef SetSSRSettings(WorkspaceHandle, const SSRSettings&);
        AssetStateRef SetAntiAliasing(WorkspaceHandle, const AntiAliasingSettings&);
        AssetStateRef SetCinematicSettings(WorkspaceHandle, const CinematicSettings&);
        AssetStateRef SetRenderScale(PipelineHandle, float);
        AssetStateRef SetMSAA(PipelineHandle, std::uint32_t samples);
        AssetStateRef SetWorkspacePipeline(WorkspaceHandle handle, PipelineHandle pipeline);
        AssetStateRef SetWorkspaceBindings(WorkspaceHandle handle, SceneHandle scene, SceneCameraHandle camera);
        AssetStateRef SetWorkspaceBindings(WorkspaceHandle workspace, CameraHandle camera) { return SetWorkspaceBindings(workspace,camera.GetScene(),camera.AsSceneCamera()); }
    private:
        AssetStateRef BindStaticShadow(WorkspaceHandle,SceneHandle,SceneLightHandle,LocalShadowSlot);
        static void RequireColorLUT(const CinematicSettings&);
        CompositorFactory() = default;
        template<typename T, typename... Args> void Submit(Args&&... args);
        RenderFrame* m_Frame = nullptr;
        mutable std::mutex m_Mutex;
        std::unordered_map<std::uint64_t, AssetStateRef> m_Pipelines, m_Workspaces;
    };
}
