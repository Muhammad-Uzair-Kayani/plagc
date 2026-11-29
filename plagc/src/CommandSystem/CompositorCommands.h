#pragma once
#include "Command.h"
#include "AssetManager/AssetState.h"
#include "Contracts/RenderSystem/CompositorSystem.h"
#include "Contracts/RenderSystem/SceneManager.h"
#include "Contracts/RenderSystem/RendererBackend.h"
#include <stdexcept>
#include <utility>

namespace plagc
{
    class CreatePipelineCommand final : public Command
    {
    public:
        CreatePipelineCommand(PipelineHandle h, std::string name, PipelineConfig config, AssetStateRef state)
            : m_Handle(h), m_Name(std::move(name)), m_Config(std::move(config)), m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override
        { m_Operation.Execute([&] { ctx.GetCompositorSystem().CreatePipeline(m_Handle,m_Name,m_Config); }); }
    private:
        PipelineHandle m_Handle; std::string m_Name; PipelineConfig m_Config; AssetOperation m_Operation;
    };
    class UpdatePipelineCommand final : public Command
    {
    public:
        UpdatePipelineCommand(PipelineHandle h, PipelineConfig config, AssetStateRef state)
            : m_Handle(h), m_Config(std::move(config)), m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override { m_Operation.Execute([&] { ctx.GetCompositorSystem().UpdatePipeline(m_Handle,m_Config); }); }
    private:
        PipelineHandle m_Handle; PipelineConfig m_Config; AssetOperation m_Operation;
    };
    class DestroyPipelineCommand final : public Command
    {
    public:
        DestroyPipelineCommand(PipelineHandle h, AssetStateRef state) : m_Handle(h), m_Operation(std::move(state),true) {}
        void Execute(RenderContext& ctx) override
        { m_Operation.Execute([&] { ctx.GetCompositorSystem().DestroyPipeline(m_Handle); }); }
    private:
        PipelineHandle m_Handle; AssetOperation m_Operation;
    };
    class CreateWorkspaceCommand final : public Command
    {
    public:
        CreateWorkspaceCommand(WorkspaceHandle h, PipelineHandle p, SceneHandle s, SceneCameraHandle c, bool enabled, AssetStateRef state, TextureHandle target = {}, ViewportSettings viewport = {}, std::vector<TextureHandle> outputs = {})
            : m_Handle(h), m_Pipeline(p), m_Scene(s), m_Camera(c), m_Enabled(enabled), m_Operation(std::move(state)), m_Target(target), m_Viewport(viewport), m_Outputs(std::move(outputs)) {}
        void Execute(RenderContext& ctx) override
        {
            m_Operation.Execute([&] {
                auto& scene = ctx.GetSceneManager(m_Scene); auto* camera = scene.GetCamera(m_Camera);
                if (!camera) throw std::invalid_argument("Unknown camera in requested scene");
                auto& compositor=ctx.GetCompositorSystem();
                if (m_Outputs.empty())
                    compositor.CreateWorkspace(m_Handle,m_Pipeline,scene,*camera,m_Enabled,m_Target,m_Viewport);
                else
                    compositor.CreateWorkspaceWithOutputs(m_Handle,m_Pipeline,scene,*camera,m_Enabled,m_Target,m_Viewport,m_Outputs);
            });
        }
    private:
        WorkspaceHandle m_Handle; PipelineHandle m_Pipeline; SceneHandle m_Scene; SceneCameraHandle m_Camera; bool m_Enabled; AssetOperation m_Operation; TextureHandle m_Target; ViewportSettings m_Viewport; std::vector<TextureHandle> m_Outputs;
    };
    class DestroyWorkspaceCommand final : public Command
    {
    public:
        DestroyWorkspaceCommand(WorkspaceHandle h, AssetStateRef state) : m_Handle(h), m_Operation(std::move(state),true) {}
        void Execute(RenderContext& ctx) override
        { m_Operation.Execute([&] { ctx.GetCompositorSystem().DestroyWorkspace(m_Handle); }); }
    private:
        WorkspaceHandle m_Handle; AssetOperation m_Operation;
    };
    // Each non-lifecycle operation publishes its own completion, independently of asset state.
    class ConfigureWorkspaceCommand final : public Command
    {
    public:
        enum class Action { Enable, Activate, Pipeline, Bindings };
        ConfigureWorkspaceCommand(WorkspaceHandle h, Action action, bool enabled, PipelineHandle p, SceneHandle s, SceneCameraHandle c, AssetStateRef state)
            : m_Handle(h), m_Action(action), m_Enabled(enabled), m_Pipeline(p), m_Scene(s), m_Camera(c), m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override
        {
            m_Operation.Execute([&] {
                auto& system = ctx.GetCompositorSystem();
                switch (m_Action)
                {
                case Action::Enable: system.SetWorkspaceEnabled(m_Handle,m_Enabled); break;
                case Action::Activate: system.SetActiveWorkspace(m_Handle); break;
                case Action::Pipeline: system.SetWorkspacePipeline(m_Handle,m_Pipeline); break;
                case Action::Bindings:
                    auto& scene = ctx.GetSceneManager(m_Scene); auto* camera = scene.GetCamera(m_Camera);
                    if (!camera) throw std::invalid_argument("Unknown camera in requested scene");
                    system.SetWorkspaceBindings(m_Handle,scene,*camera); break;
                }
            });
        }
    private:
        WorkspaceHandle m_Handle; Action m_Action; bool m_Enabled; PipelineHandle m_Pipeline;
        SceneHandle m_Scene; SceneCameraHandle m_Camera; AssetOperation m_Operation;
    };
    class WorkspaceOutputCommand final : public Command {
    public:
        WorkspaceOutputCommand(WorkspaceHandle h, TextureHandle target, AssetStateRef state):m_Handle(h),m_Target(target),m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override { m_Operation.Execute([&]{ctx.GetCompositorSystem().SetWorkspaceRenderTarget(m_Handle,m_Target);}); }
    private:
        WorkspaceHandle m_Handle; TextureHandle m_Target; AssetOperation m_Operation;
    };
    class WorkspaceOrderCommand final : public Command
    {
    public:
        WorkspaceOrderCommand(std::vector<WorkspaceHandle> order,AssetStateRef state)
            : m_Order(std::move(order)),m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override
        { m_Operation.Execute([&] { ctx.GetCompositorSystem().SetWorkspaceOrder(m_Order); }); }
    private:
        std::vector<WorkspaceHandle> m_Order;
        AssetOperation m_Operation;
    };
    class WorkspaceExternalOutputsCommand final : public Command
    {
    public:
        WorkspaceExternalOutputsCommand(WorkspaceHandle h,std::vector<TextureHandle> outputs,AssetStateRef state)
            : m_Handle(h),m_Outputs(std::move(outputs)),m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override
        { m_Operation.Execute([&] { ctx.GetCompositorSystem().SetWorkspaceExternalOutputs(m_Handle,m_Outputs); }); }
    private:
        WorkspaceHandle m_Handle;
        std::vector<TextureHandle> m_Outputs;
        AssetOperation m_Operation;
    };
    class WorkspaceViewportCommand final : public Command {
    public:
        WorkspaceViewportCommand(WorkspaceHandle h, ViewportSettings v, AssetStateRef state):m_Handle(h),m_Viewport(v),m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override { m_Operation.Execute([&]{ctx.GetCompositorSystem().SetViewport(m_Handle,m_Viewport);}); }
    private:
        WorkspaceHandle m_Handle; ViewportSettings m_Viewport; AssetOperation m_Operation;
    };
    class WorkspaceSettingsCommand final : public Command {
    public:
        WorkspaceSettingsCommand(WorkspaceHandle h, std::optional<WorkspaceSettings> settings, AssetStateRef state)
            : m_Handle(h),m_Settings(std::move(settings)),m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override { m_Operation.Execute([&]{
            if (m_Settings) ValidateWorkspaceSettings(*m_Settings);
            ctx.GetCompositorSystem().ApplyWorkspaceSettings(m_Handle,m_Settings);
        }); }
    private:
        WorkspaceHandle m_Handle; std::optional<WorkspaceSettings> m_Settings; AssetOperation m_Operation;
    };
    class WorkspaceShadowCommand final : public Command {
    public:
        enum class Action { Bind, Clear, Invalidate, ResetHistory };
        WorkspaceShadowCommand(WorkspaceHandle h,Action action,SceneHandle scene,SceneLightHandle light,LocalShadowSlot slot,AssetStateRef state)
            : m_Handle(h),m_Action(action),m_Scene(scene),m_Light(light),m_Slot(slot),m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override { m_Operation.Execute([&]{
            auto& system=ctx.GetCompositorSystem();
            switch(m_Action) {
            case Action::Bind: ValidateLocalShadowSlot(m_Slot); system.SetStaticShadow(m_Handle,ctx.GetSceneManager(m_Scene),m_Light,m_Slot); break;
            case Action::Clear: ValidateLocalShadowSlot(m_Slot); system.ClearStaticShadow(m_Handle,m_Slot); break;
            case Action::Invalidate: system.InvalidateShadows(m_Handle); break;
            case Action::ResetHistory: system.ResetCameraHistory(m_Handle); break;
            default: throw std::invalid_argument("Invalid workspace operation");
            }
        }); }
    private:
        WorkspaceHandle m_Handle; Action m_Action; SceneHandle m_Scene; SceneLightHandle m_Light; LocalShadowSlot m_Slot; AssetOperation m_Operation;
    };
    class WorkspaceHDRCommand final : public Command {
    public:
        WorkspaceHDRCommand(WorkspaceHandle h, std::optional<HDRSettings> settings, AssetStateRef state)
            : m_Handle(h),m_Settings(std::move(settings)),m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override { m_Operation.Execute([&]{
            if (m_Settings) ValidateHDRSettings(*m_Settings);
            ctx.GetCompositorSystem().SetHDRSettings(m_Handle,m_Settings);
        }); }
    private:
        WorkspaceHandle m_Handle; std::optional<HDRSettings> m_Settings; AssetOperation m_Operation;
    };
    class WorkspaceSSAOCommand final : public Command {
    public:
        WorkspaceSSAOCommand(WorkspaceHandle h, SSAOSettings settings, AssetStateRef state)
            : m_Handle(h),m_Settings(settings),m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override { m_Operation.Execute([&]{
            ValidateSSAOSettings(m_Settings);
            auto& compositor=ctx.GetCompositorSystem();
            auto settings=compositor.GetHDRSettings(m_Handle);
            settings.SSAO=m_Settings;
            compositor.SetHDRSettings(m_Handle,settings);
        }); }
    private:
        WorkspaceHandle m_Handle; SSAOSettings m_Settings; AssetOperation m_Operation;
    };
    class WorkspaceSSRCommand final : public Command {
    public:
        WorkspaceSSRCommand(WorkspaceHandle h, SSRSettings settings, AssetStateRef state)
            : m_Handle(h),m_Settings(settings),m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override { m_Operation.Execute([&]{
            ValidateSSRSettings(m_Settings);
            auto& compositor=ctx.GetCompositorSystem();
            auto settings=compositor.GetHDRSettings(m_Handle);
            settings.SSR=m_Settings;
            compositor.SetHDRSettings(m_Handle,settings);
        }); }
    private:
        WorkspaceHandle m_Handle; SSRSettings m_Settings; AssetOperation m_Operation;
    };
    class WorkspaceAACommand final : public Command {
    public:
        WorkspaceAACommand(WorkspaceHandle h, AntiAliasingSettings settings, AssetStateRef state)
            : m_Handle(h),m_Settings(settings),m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override { m_Operation.Execute([&]{
            ValidateAntiAliasingSettings(m_Settings);
            auto& compositor=ctx.GetCompositorSystem();
            auto settings=compositor.GetHDRSettings(m_Handle);
            settings.AntiAliasing=m_Settings;
            compositor.SetHDRSettings(m_Handle,settings);
        }); }
    private:
        WorkspaceHandle m_Handle; AntiAliasingSettings m_Settings; AssetOperation m_Operation;
    };
    class WorkspaceCinematicCommand final : public Command {
    public:
        WorkspaceCinematicCommand(WorkspaceHandle h, CinematicSettings settings, AssetStateRef state)
            : m_Handle(h),m_Settings(settings),m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override { m_Operation.Execute([&]{
            ValidateCinematicSettings(m_Settings);
            auto& compositor=ctx.GetCompositorSystem();
            auto settings=compositor.GetHDRSettings(m_Handle);
            settings.Cinematic=m_Settings;
            compositor.SetHDRSettings(m_Handle,settings);
        }); }
    private:
        WorkspaceHandle m_Handle; CinematicSettings m_Settings; AssetOperation m_Operation;
    };
    class PipelineRenderScaleCommand final : public Command {
    public:
        PipelineRenderScaleCommand(PipelineHandle h, float scale, AssetStateRef state)
            : m_Handle(h),m_Scale(scale),m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override { m_Operation.Execute([&]{
            ValidateRenderScale(m_Scale);
            auto& compositor=ctx.GetCompositorSystem();
            auto config=compositor.GetPipeline(m_Handle).GetConfig();
            if (!config.HDR) throw std::invalid_argument("Render scaling requires built-in HDR");
            if (config.RenderScale==m_Scale) return;
            config.RenderScale=m_Scale;
            compositor.UpdatePipeline(m_Handle,config);
        }); }
    private:
        PipelineHandle m_Handle; float m_Scale; AssetOperation m_Operation;
    };
    class PipelineMSAACommand final : public Command {
    public:
        PipelineMSAACommand(PipelineHandle h, std::uint32_t samples, AssetStateRef state)
            : m_Handle(h),m_Samples(samples),m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override { m_Operation.Execute([&]{
            ValidateMSAASamples(m_Samples);
            auto& compositor=ctx.GetCompositorSystem();
            auto config=compositor.GetPipeline(m_Handle).GetConfig();
            if (!config.HDR) throw std::invalid_argument("MSAA requires built-in HDR");
            if (config.MSAASamples==m_Samples) return;
            config.MSAASamples=m_Samples;
            compositor.UpdatePipeline(m_Handle,config);
        }); }
    private:
        PipelineHandle m_Handle; std::uint32_t m_Samples; AssetOperation m_Operation;
    };
    class SetVSyncCommand final : public Command
    {
    public:
        SetVSyncCommand(bool enabled, AssetStateRef state) : m_Enabled(enabled), m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override { m_Operation.Execute([&] { ctx.GetBackend().SetVSync(m_Enabled); }); }
    private:
        bool m_Enabled; AssetOperation m_Operation;
    };
}
