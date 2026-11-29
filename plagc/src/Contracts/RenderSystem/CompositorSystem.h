#pragma once
#include "PipelineDefinition.h"
#include "Workspace.h"
#include <vector>
#include "AssetManager/SceneHandle.h"
namespace plagc
{
    class SceneManager;
    class Camera;
    class CompositorSystem
    {
    public:
        virtual ~CompositorSystem() = default;
        virtual void CreatePipeline(PipelineHandle handle, const std::string& name, const PipelineConfig& config) = 0;
        virtual void UpdatePipeline(PipelineHandle handle, const PipelineConfig& config) = 0;
        virtual void DestroyPipeline(PipelineHandle handle) = 0;
        virtual const PipelineDefinition& GetPipeline(PipelineHandle handle) const = 0;
        virtual void CreateWorkspace(WorkspaceHandle handle, PipelineHandle pipeline, SceneManager& scene, Camera& camera, bool enabled = false, TextureHandle target = {}, ViewportSettings viewport = {}) = 0;
        virtual void CreateWorkspaceWithOutputs(WorkspaceHandle,PipelineHandle,SceneManager&,Camera&,
            bool,TextureHandle,ViewportSettings,const std::vector<TextureHandle>&)
        { throw std::logic_error("External workspace channels unavailable"); }
        virtual void DestroyWorkspace(WorkspaceHandle handle) = 0;
        virtual const Workspace& GetWorkspace(WorkspaceHandle handle) const = 0;
        virtual void SetWorkspaceEnabled(WorkspaceHandle handle, bool enabled) = 0;
        virtual void SetActiveWorkspace(WorkspaceHandle handle) = 0;
        virtual void SetWorkspacePipeline(WorkspaceHandle handle, PipelineHandle pipeline) = 0;
        virtual void SetWorkspaceOrder(const std::vector<WorkspaceHandle>&)
        { throw std::logic_error("Workspace ordering unavailable"); }
        virtual void SetWorkspaceExternalOutputs(WorkspaceHandle,const std::vector<TextureHandle>&)
        { throw std::logic_error("External workspace channels unavailable"); }
        virtual void SetWorkspaceRenderTarget(WorkspaceHandle, TextureHandle) = 0;
        virtual void ValidateReflectionConfiguration(const SceneManager&) const = 0;
        virtual void SetViewport(WorkspaceHandle, ViewportSettings) = 0;
        // nullopt restores the reusable pipeline defaults. Overrides are complete snapshots.
        virtual void ApplyWorkspaceSettings(WorkspaceHandle, const std::optional<WorkspaceSettings>&) = 0;
        virtual WorkspaceSettings GetWorkspaceSettings(WorkspaceHandle) const = 0;
        virtual void SetHDRSettings(WorkspaceHandle, const std::optional<HDRSettings>&) = 0;
        virtual HDRSettings GetHDRSettings(WorkspaceHandle) const = 0;
        virtual void SetStaticShadow(WorkspaceHandle, SceneManager&, SceneLightHandle, LocalShadowSlot) = 0;
        virtual void ClearStaticShadow(WorkspaceHandle, LocalShadowSlot) = 0;
        virtual void InvalidateShadows(WorkspaceHandle) = 0;
        virtual void ResetCameraHistory(WorkspaceHandle) = 0;
        virtual void SetWorkspaceBindings(WorkspaceHandle handle, SceneManager& scene, Camera& camera) = 0;
    };
}
