#include "pch.h"
#include <unordered_set>
#include "CompositorFactory.h"
#include "SceneFactory.h"
#include "ResourceFactory.h"
#include "CommandSystem/CompositorCommands.h"
#include "CommandSystem/CommandAllocator.h"
#include "PingPong/RenderFrame.h"
#include <cmath>
#include <stdexcept>
#include <utility>

namespace plagc
{
    namespace
    {
        bool Available(AssetState s) { return s == AssetState::Requested || s == AssetState::Loading || s == AssetState::Ready; }
        AssetStateRef NewRequest() { return std::make_shared<std::atomic<AssetState>>(AssetState::Requested); }
        AssetState ReadState(const std::unordered_map<std::uint64_t, AssetStateRef>& records, std::uint64_t id)
        { auto it = records.find(id); return it == records.end() ? AssetState::Unloaded : it->second->load(std::memory_order_acquire); }
        void Require(const std::unordered_map<std::uint64_t, AssetStateRef>& records, std::uint64_t id)
        { if (!Available(ReadState(records,id))) throw std::invalid_argument("Compositor handle is unavailable"); }
        void RequireBindings(SceneHandle scene, SceneCameraHandle camera)
        {
            auto& factory = SceneFactory::Get();
            if (!Available(factory.GetSceneState(scene)) || !Available(factory.GetCameraState(scene,camera))) throw std::invalid_argument("Scene or camera unavailable");
        }
        void ValidateConfig(const PipelineConfig& cfg)
        {
            ValidatePipelineConfig(cfg);
        }
    }
    void CompositorFactory::RequireColorLUT(const CinematicSettings& settings)
    {
        if (settings.ColorLUT && ResourceFactory::Get().RequireTextureKind(settings.ColorLUT.AsResource())!=TextureKind::Lookup2D)
            throw std::invalid_argument("Color LUT requires a typed lookup texture");
    }
    CompositorFactory& CompositorFactory::Get() { static CompositorFactory instance; return instance; }
    void CompositorFactory::Initialize(RenderFrame& frame)
    { if (m_Frame) throw std::logic_error("CompositorFactory already initialized"); m_Frame = &frame; }
    void CompositorFactory::Shutdown() noexcept { m_Pipelines.clear(); m_Workspaces.clear(); m_Frame = nullptr; }
    template<typename T, typename... Args> void CompositorFactory::Submit(Args&&... args)
    {
        if (!m_Frame) throw std::logic_error("CompositorFactory is not initialized");
        auto& allocator = CommandAllocator::Get(); auto* command = allocator.Allocate<T>(std::forward<Args>(args)...);
        try { if (!m_Frame->PushCommand(command)) throw std::runtime_error("Render command queue is full"); }
        catch (...) { allocator.DeAllocate(command); throw; }
    }
    PipelineHandle CompositorFactory::CreatePipelineDefinition(const std::string& name, const PipelineConfig& config)
    {
        if (name.empty()) throw std::invalid_argument("Pipeline name cannot be empty"); ValidateConfig(config); if (config.HDR) RequireColorLUT(config.HDR->Cinematic);
        std::lock_guard lock(m_Mutex); PipelineHandle handle{NextCompositorIdentity()}; auto state = NewRequest();
        m_Pipelines.emplace(handle.Value,state);
        try { Submit<CreatePipelineCommand>(handle,name,config,state); }
        catch (...) { m_Pipelines.erase(handle.Value); throw; }
        return handle;
    }
    WorkspaceHandle CompositorFactory::CreateWorkspace(PipelineHandle pipeline, SceneHandle scene, SceneCameraHandle camera, bool enabled, TextureHandle target, ViewportSettings viewport)
    {
        ValidateViewport(viewport);
        if (target) ResourceFactory::Get().RequireRenderTargetRequest(target.AsResource());
        RequireBindings(scene,camera);
        std::lock_guard lock(m_Mutex); Require(m_Pipelines,pipeline.Value);
        WorkspaceHandle handle{NextCompositorIdentity()}; auto state = NewRequest(); m_Workspaces.emplace(handle.Value,state);
        try { Submit<CreateWorkspaceCommand>(handle,pipeline,scene,camera,enabled,state,target,viewport); }
        catch (...) { m_Workspaces.erase(handle.Value); throw; }
        return handle;
    }
    WorkspaceHandle CompositorFactory::CreateWorkspaceWithOutputs(PipelineHandle pipeline,SceneHandle scene,SceneCameraHandle camera,
        TextureHandle primary,const std::vector<TextureHandle>& outputs,bool enabled)
    {
        if (outputs.empty()) return CreateWorkspace(pipeline,scene,camera,enabled,primary);
        if (primary) ResourceFactory::Get().RequireRenderTargetRequest(primary.AsResource());
        for (auto output:outputs) ResourceFactory::Get().RequireRenderTargetRequest(output.AsResource());
        RequireBindings(scene,camera);
        std::lock_guard lock(m_Mutex);
        Require(m_Pipelines,pipeline.Value);
        WorkspaceHandle handle{NextCompositorIdentity()};
        auto state=NewRequest();
        m_Workspaces.emplace(handle.Value,state);
        try { Submit<CreateWorkspaceCommand>(handle,pipeline,scene,camera,enabled,state,primary,ViewportSettings{},outputs); }
        catch (...) { m_Workspaces.erase(handle.Value); throw; }
        return handle;
    }
    AssetStateRef CompositorFactory::UpdatePipelineDefinition(PipelineHandle handle, const PipelineConfig& config)
    {
        ValidateConfig(config); if (config.HDR) RequireColorLUT(config.HDR->Cinematic); std::lock_guard lock(m_Mutex); Require(m_Pipelines,handle.Value); auto state = NewRequest();
        Submit<UpdatePipelineCommand>(handle,config,state); return state;
    }
    void CompositorFactory::DestroyPipelineDefinition(PipelineHandle handle)
    {
        std::lock_guard lock(m_Mutex); auto it = m_Pipelines.find(handle.Value);
        if (it == m_Pipelines.end() || it->second->load() != AssetState::Ready) throw std::invalid_argument("Pipeline is not ready");
        it->second->store(AssetState::ReleaseRequested);
        try { Submit<DestroyPipelineCommand>(handle,it->second); } catch (...) { it->second->store(AssetState::Ready); throw; }
    }
    void CompositorFactory::DestroyWorkspace(WorkspaceHandle handle)
    {
        std::lock_guard lock(m_Mutex); auto it = m_Workspaces.find(handle.Value);
        if (it == m_Workspaces.end() || it->second->load() != AssetState::Ready) throw std::invalid_argument("Workspace is not ready");
        it->second->store(AssetState::ReleaseRequested);
        try { Submit<DestroyWorkspaceCommand>(handle,it->second); } catch (...) { it->second->store(AssetState::Ready); throw; }
    }
    AssetState CompositorFactory::GetPipelineState(PipelineHandle h) const { std::lock_guard lock(m_Mutex); return ReadState(m_Pipelines,h.Value); }
    AssetState CompositorFactory::GetWorkspaceState(WorkspaceHandle h) const { std::lock_guard lock(m_Mutex); return ReadState(m_Workspaces,h.Value); }
    AssetStateRef CompositorFactory::SetActiveWorkspace(WorkspaceHandle h)
    {
        std::lock_guard lock(m_Mutex); Require(m_Workspaces,h.Value); auto state = NewRequest();
        Submit<ConfigureWorkspaceCommand>(h,ConfigureWorkspaceCommand::Action::Activate,false,PipelineHandle{},InvalidScene,InvalidSceneCamera,state); return state;
    }
    AssetStateRef CompositorFactory::SetWorkspaceEnabled(WorkspaceHandle h, bool enabled)
    {
        std::lock_guard lock(m_Mutex); Require(m_Workspaces,h.Value); auto state = NewRequest();
        Submit<ConfigureWorkspaceCommand>(h,ConfigureWorkspaceCommand::Action::Enable,enabled,PipelineHandle{},InvalidScene,InvalidSceneCamera,state); return state;
    }
    AssetStateRef CompositorFactory::SetWorkspaceRenderTarget(WorkspaceHandle h, TextureHandle target)
    {
        if (target) ResourceFactory::Get().RequireRenderTargetRequest(target.AsResource());
        std::lock_guard lock(m_Mutex); Require(m_Workspaces,h.Value); auto state=NewRequest();
        Submit<WorkspaceOutputCommand>(h,target,state); return state;
    }
    AssetStateRef CompositorFactory::SetWorkspaceOrder(const std::vector<WorkspaceHandle>& order)
    {
        std::lock_guard lock(m_Mutex);
        std::unordered_set<std::uint64_t> unique;
        for (auto handle:order) {
            Require(m_Workspaces,handle.Value);
            if (!unique.insert(handle.Value).second) throw std::invalid_argument("Duplicate workspace in execution order");
        }
        auto state=NewRequest();
        Submit<WorkspaceOrderCommand>(order,state);
        return state;
    }
    AssetStateRef CompositorFactory::SetWorkspaceExternalOutputs(WorkspaceHandle h,const std::vector<TextureHandle>& outputs)
    {
        std::lock_guard lock(m_Mutex);
        Require(m_Workspaces,h.Value);
        for (const auto output:outputs) ResourceFactory::Get().RequireRenderTargetRequest(output.AsResource());
        auto state=NewRequest();
        Submit<WorkspaceExternalOutputsCommand>(h,outputs,state);
        return state;
    }
    AssetStateRef CompositorFactory::SetViewport(WorkspaceHandle h, ViewportSettings viewport)
    {
        ValidateViewport(viewport); std::lock_guard lock(m_Mutex); Require(m_Workspaces,h.Value); auto state=NewRequest();
        Submit<WorkspaceViewportCommand>(h,viewport,state); return state;
    }
    AssetStateRef CompositorFactory::ApplyWorkspaceSettings(WorkspaceHandle h, const WorkspaceSettings& settings)
    {
        ValidateWorkspaceSettings(settings); std::lock_guard lock(m_Mutex); Require(m_Workspaces,h.Value); auto state=NewRequest();
        Submit<WorkspaceSettingsCommand>(h,std::optional<WorkspaceSettings>{settings},state); return state;
    }
    AssetStateRef CompositorFactory::ResetWorkspaceSettings(WorkspaceHandle h)
    {
        std::lock_guard lock(m_Mutex); Require(m_Workspaces,h.Value); auto state=NewRequest();
        Submit<WorkspaceSettingsCommand>(h,std::nullopt,state); return state;
    }
    AssetStateRef CompositorFactory::BindStaticShadow(WorkspaceHandle h,SceneHandle scene,SceneLightHandle light,LocalShadowSlot slot)
    {
        ValidateLocalShadowSlot(slot);
        auto& scenes=SceneFactory::Get();
        if (!Available(scenes.GetSceneState(scene)) || !Available(scenes.GetLightState(scene,light))) throw std::invalid_argument("Light unavailable");
        std::lock_guard lock(m_Mutex); Require(m_Workspaces,h.Value); auto state=NewRequest();
        Submit<WorkspaceShadowCommand>(h,WorkspaceShadowCommand::Action::Bind,scene,light,slot,state); return state;
    }
    AssetStateRef CompositorFactory::SetStaticShadow(WorkspaceHandle h,PointLightHandle light,std::uint8_t slot)
    { return BindStaticShadow(h,light.GetScene(),light.AsSceneLight(),{LocalShadowType::Point,slot}); }
    AssetStateRef CompositorFactory::SetStaticShadow(WorkspaceHandle h,SpotLightHandle light,std::uint8_t slot)
    { return BindStaticShadow(h,light.GetScene(),light.AsSceneLight(),{LocalShadowType::Spot,slot}); }
    AssetStateRef CompositorFactory::ClearStaticShadow(WorkspaceHandle h,LocalShadowSlot slot)
    {
        ValidateLocalShadowSlot(slot); std::lock_guard lock(m_Mutex); Require(m_Workspaces,h.Value); auto state=NewRequest();
        Submit<WorkspaceShadowCommand>(h,WorkspaceShadowCommand::Action::Clear,InvalidScene,InvalidSceneLight,slot,state); return state;
    }
    AssetStateRef CompositorFactory::InvalidateShadows(WorkspaceHandle h)
    {
        std::lock_guard lock(m_Mutex); Require(m_Workspaces,h.Value); auto state=NewRequest();
        Submit<WorkspaceShadowCommand>(h,WorkspaceShadowCommand::Action::Invalidate,InvalidScene,InvalidSceneLight,LocalShadowSlot{},state); return state;
    }
    AssetStateRef CompositorFactory::ResetCameraHistory(WorkspaceHandle h)
    {
        std::lock_guard lock(m_Mutex); Require(m_Workspaces,h.Value); auto state=NewRequest();
        Submit<WorkspaceShadowCommand>(h,WorkspaceShadowCommand::Action::ResetHistory,InvalidScene,InvalidSceneLight,LocalShadowSlot{},state); return state;
    }
    AssetStateRef CompositorFactory::SetHDRSettings(WorkspaceHandle h, const HDRSettings& settings)
    {
        ValidateHDRSettings(settings); RequireColorLUT(settings.Cinematic);
        std::lock_guard lock(m_Mutex); Require(m_Workspaces,h.Value); auto state=NewRequest();
        Submit<WorkspaceHDRCommand>(h,settings,state); return state;
    }
    AssetStateRef CompositorFactory::SetSSAOSettings(WorkspaceHandle h,const SSAOSettings& settings)
    {
        ValidateSSAOSettings(settings);
        std::lock_guard lock(m_Mutex); Require(m_Workspaces,h.Value); auto state=NewRequest();
        Submit<WorkspaceSSAOCommand>(h,settings,state); return state;
    }
    AssetStateRef CompositorFactory::SetSSRSettings(WorkspaceHandle h,const SSRSettings& settings)
    {
        ValidateSSRSettings(settings);
        std::lock_guard lock(m_Mutex); Require(m_Workspaces,h.Value); auto state=NewRequest();
        Submit<WorkspaceSSRCommand>(h,settings,state); return state;
    }
    AssetStateRef CompositorFactory::SetAntiAliasing(WorkspaceHandle h,const AntiAliasingSettings& settings)
    {
        ValidateAntiAliasingSettings(settings);
        std::lock_guard lock(m_Mutex); Require(m_Workspaces,h.Value); auto state=NewRequest();
        Submit<WorkspaceAACommand>(h,settings,state); return state;
    }
    AssetStateRef CompositorFactory::SetCinematicSettings(WorkspaceHandle h,const CinematicSettings& settings)
    {
        ValidateCinematicSettings(settings); RequireColorLUT(settings);
        std::lock_guard lock(m_Mutex); Require(m_Workspaces,h.Value); auto state=NewRequest();
        Submit<WorkspaceCinematicCommand>(h,settings,state); return state;
    }
    AssetStateRef CompositorFactory::SetRenderScale(PipelineHandle h,float scale)
    {
        ValidateRenderScale(scale);
        std::lock_guard lock(m_Mutex); Require(m_Pipelines,h.Value); auto state=NewRequest();
        Submit<PipelineRenderScaleCommand>(h,scale,state); return state;
    }
    AssetStateRef CompositorFactory::SetMSAA(PipelineHandle h,std::uint32_t samples)
    {
        ValidateMSAASamples(samples);
        std::lock_guard lock(m_Mutex); Require(m_Pipelines,h.Value); auto state=NewRequest();
        Submit<PipelineMSAACommand>(h,samples,state); return state;
    }
    AssetStateRef CompositorFactory::ResetHDRSettings(WorkspaceHandle h)
    {
        std::lock_guard lock(m_Mutex); Require(m_Workspaces,h.Value); auto state=NewRequest();
        Submit<WorkspaceHDRCommand>(h,std::nullopt,state); return state;
    }
    AssetStateRef CompositorFactory::SetWorkspacePipeline(WorkspaceHandle h, PipelineHandle p)
    {
        std::lock_guard lock(m_Mutex); Require(m_Workspaces,h.Value); Require(m_Pipelines,p.Value); auto state = NewRequest();
        Submit<ConfigureWorkspaceCommand>(h,ConfigureWorkspaceCommand::Action::Pipeline,false,p,InvalidScene,InvalidSceneCamera,state); return state;
    }
    AssetStateRef CompositorFactory::SetWorkspaceBindings(WorkspaceHandle h, SceneHandle scene, SceneCameraHandle camera)
    {
        RequireBindings(scene,camera);
        std::lock_guard lock(m_Mutex); Require(m_Workspaces,h.Value); auto state = NewRequest();
        Submit<ConfigureWorkspaceCommand>(h,ConfigureWorkspaceCommand::Action::Bindings,false,PipelineHandle{},scene,camera,state); return state;
    }
}
