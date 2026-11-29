#pragma once
#include "Command.h"
#include "AssetManager/AssetState.h"
#include "Contracts/RenderSystem/SceneManager.h"
#include "Contracts/RenderSystem/MaterialSystem.h"
#include "Contracts/RenderSystem/CompositorSystem.h"
namespace plagc
{
    class SetAreaLightShadingCommand final : public Command
    {
    public:
        SetAreaLightShadingCommand(AreaLightShadingSettings s, AssetStateRef state) : m_Settings(s), m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override
        { m_Operation.Execute([&] { ValidateAreaLightShading(m_Settings); ctx.GetMaterialSystem().SetAreaLightShading(m_Settings); }); }
    private:
        AreaLightShadingSettings m_Settings; AssetOperation m_Operation;
    };
    class SetForwardLightingCommand final : public Command
    {
    public:
        SetForwardLightingCommand(SceneHandle scene, ForwardLightingSettings settings, AssetStateRef state)
            : m_Scene(scene), m_Settings(settings), m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override { m_Operation.Execute([&] { ctx.GetSceneManager(m_Scene).SetForwardLighting(m_Settings); }); }
    private:
        SceneHandle m_Scene; ForwardLightingSettings m_Settings; AssetOperation m_Operation;
    };
    class SetAmbientLightCommand final : public Command
    {
    public:
        SetAmbientLightCommand(SceneHandle scene, AmbientLightProperties settings, AssetStateRef state)
            : m_Scene(scene), m_Settings(settings), m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override { m_Operation.Execute([&] { ctx.GetSceneManager(m_Scene).SetAmbientLight(m_Settings); }); }
    private:
        SceneHandle m_Scene; AmbientLightProperties m_Settings; AssetOperation m_Operation;
    };

    class GlobalIlluminationCommand final : public Command
    {
    public:
        enum class Action { Build, Rebuild, Power, Clear };
        GlobalIlluminationCommand(SceneHandle scene,Action action,InstantRadiositySettings settings,float power,AssetStateRef state)
            : m_Scene(scene),m_Action(action),m_Settings(settings),m_Power(power),m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override
        {
            m_Operation.Execute([&] {
                auto& gi = ctx.GetSceneManager(m_Scene).GetGlobalIlluminationSystem();
                switch (m_Action)
                {
                case Action::Build: ValidateInstantRadiosity(m_Settings); gi.BuildInstantRadiosity(m_Settings); break;
                case Action::Rebuild: gi.Rebuild(); break;
                case Action::Power:
                    if (!std::isfinite(m_Power) || m_Power < 0) throw std::invalid_argument("Invalid GI power");
                    gi.SetPower(m_Power); break;
                case Action::Clear: gi.Clear(); break;
                }
            });
        }
    private:
        SceneHandle m_Scene; Action m_Action; InstantRadiositySettings m_Settings; float m_Power; AssetOperation m_Operation;
    };
    class BuildIrradianceVolumeCommand final : public Command
    {
    public:
        BuildIrradianceVolumeCommand(SceneHandle scene,IrradianceVolumeSettings s,AssetStateRef state)
            : m_Scene(scene),m_Settings(s),m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override
        { m_Operation.Execute([&] { ValidateIrradianceVolume(m_Settings); ctx.GetSceneManager(m_Scene).GetGlobalIlluminationSystem().BuildIrradianceVolume(m_Settings); }); }
    private:
        SceneHandle m_Scene; IrradianceVolumeSettings m_Settings; AssetOperation m_Operation;
    };
    class BuildVoxelConeTracingCommand final : public Command
    {
    public:
        BuildVoxelConeTracingCommand(SceneHandle scene,VoxelConeTracingSettings s,AssetStateRef state)
            : m_Scene(scene),m_Settings(std::move(s)),m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override
        {
            m_Operation.Execute([&] {
                ValidateVoxelConeTracing(m_Settings);
                auto& scene=ctx.GetSceneManager(m_Scene);
                for (auto h : m_Settings.Items) if (!scene.GetItem(h)) throw std::invalid_argument("Unknown or foreign voxel item");
                scene.GetGlobalIlluminationSystem().BuildVoxelConeTracing(m_Settings);
            });
        }
    private:
        SceneHandle m_Scene; VoxelConeTracingSettings m_Settings; AssetOperation m_Operation;
    };
    class UpdateVoxelLightingCommand final : public Command
    {
    public:
        UpdateVoxelLightingCommand(SceneHandle scene,AssetStateRef state) : m_Scene(scene),m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override
        { m_Operation.Execute([&] { ctx.GetSceneManager(m_Scene).GetGlobalIlluminationSystem().UpdateVoxelLighting(); }); }
    private:
        SceneHandle m_Scene; AssetOperation m_Operation;
    };
    class RasterIrradianceFieldCommand final : public Command
    {
    public:
        RasterIrradianceFieldCommand(SceneHandle scene,std::optional<IrradianceFieldSettings> settings,AssetStateRef state)
            : m_Scene(scene),m_Settings(std::move(settings)),m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override
        {
            m_Operation.Execute([&] {
                auto& gi=ctx.GetSceneManager(m_Scene).GetGlobalIlluminationSystem();
                if (m_Settings) gi.BuildRasterIrradianceField(*m_Settings);
                else gi.InvalidateIrradianceField();
            });
        }
    private:
        SceneHandle m_Scene;
        std::optional<IrradianceFieldSettings> m_Settings;
        AssetOperation m_Operation;
    };
    class UpdateIrradianceFieldCommand final : public Command
    {
    public:
        UpdateIrradianceFieldCommand(SceneHandle scene,std::uint32_t probes,AssetStateRef state) : m_Scene(scene),m_Probes(probes),m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override
        { m_Operation.Execute([&] { if (!m_Probes || m_Probes>1024) throw std::invalid_argument("Invalid field update budget"); ctx.GetSceneManager(m_Scene).GetGlobalIlluminationSystem().UpdateIrradianceField(m_Probes); }); }
    private:
        SceneHandle m_Scene; std::uint32_t m_Probes; AssetOperation m_Operation;
    };
    class ConfigureReflectionCommand final : public Command
    {
    public:
        ConfigureReflectionCommand(SceneHandle scene,ReflectionSettings settings,bool clear,AssetStateRef state)
            : m_Scene(scene),m_Settings(std::move(settings)),m_Clear(clear),m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override
        {
            m_Operation.Execute([&] {
                auto& scene=ctx.GetSceneManager(m_Scene); auto& reflections=scene.GetReflectionSystem();
                if (m_Clear) reflections.Clear();
                else { ValidateReflectionSettings(m_Settings); ctx.GetCompositorSystem().ValidateReflectionConfiguration(scene); reflections.Configure(m_Settings); }
            });
        }
    private:
        SceneHandle m_Scene; ReflectionSettings m_Settings; bool m_Clear; AssetOperation m_Operation;
    };
    class MaterialReflectionCommand final : public Command
    {
    public:
        MaterialReflectionCommand(SceneHandle scene,PBSMaterialHandle material,SceneReflectionProbeHandle probe,bool clear,AssetStateRef state)
            : m_Scene(scene),m_Material(material),m_Probe(probe),m_Clear(clear),m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override
        {
            m_Operation.Execute([&] {
                auto* material=ctx.GetMaterialSystem().GetMaterial(m_Material.AsMaterial());
                if (!m_Material || !material || material->GetType()!=MaterialType::PBS) throw std::invalid_argument("Invalid PBS material");
                auto& system=ctx.GetSceneManager(m_Scene).GetReflectionSystem();
                if (m_Clear) system.ClearMaterialProbe(m_Material);
                else { if (!m_Probe) throw std::invalid_argument("Invalid probe handle"); system.GetProbe(m_Probe); system.AssignMaterialProbe(m_Material,m_Probe); }
            });
        }
    private:
        SceneHandle m_Scene; PBSMaterialHandle m_Material; SceneReflectionProbeHandle m_Probe; bool m_Clear; AssetOperation m_Operation;
    };
    class ReflectionProbeCommand final : public Command
    {
    public:
        enum class Action { Create, Settings, Enabled, Update, Destroy };
        ReflectionProbeCommand(ReflectionProbeHandle h,Action action,std::string name,ReflectionProbeSettings settings,bool enabled,AssetStateRef state)
            : m_Handle(h),m_Action(action),m_Name(std::move(name)),m_Settings(settings),m_Enabled(enabled),m_Operation(std::move(state),action==Action::Destroy) {}
        void Execute(RenderContext& ctx) override
        {
            m_Operation.Execute([&] {
                if (!m_Handle) throw std::invalid_argument("Invalid probe handle");
                auto& system = ctx.GetSceneManager(m_Handle.GetScene()).GetReflectionSystem();
                auto h = m_Handle.AsSceneProbe();
                switch (m_Action)
                {
                case Action::Create: ValidateReflectionProbe(m_Settings); system.CreateProbe(h,m_Name,m_Settings); break;
                case Action::Settings: ValidateReflectionProbe(m_Settings); system.GetProbe(h).SetSettings(m_Settings); break;
                case Action::Enabled: system.GetProbe(h).SetEnabled(m_Enabled); break;
                case Action::Update: system.GetProbe(h).RequestUpdate(); break;
                case Action::Destroy: system.DestroyProbe(h); break;
                }
            });
        }
    private:
        ReflectionProbeHandle m_Handle; Action m_Action; std::string m_Name; ReflectionProbeSettings m_Settings; bool m_Enabled; AssetOperation m_Operation;
    };
    template<typename F> class ConfigurePlanarReflectionCommand final : public Command
    {
    public:
        ConfigurePlanarReflectionCommand(SceneHandle scene,F function,AssetStateRef state,bool release)
            : m_Scene(scene),m_Function(std::move(function)),m_Operation(std::move(state),release) {}
        void Execute(RenderContext& ctx) override
        { m_Operation.Execute([&] { m_Function(ctx.GetSceneManager(m_Scene).GetReflectionSystem()); }); }
    private:
        SceneHandle m_Scene;
        F m_Function;
        AssetOperation m_Operation;
    };
}
