#include "pch.h"
#include "RenderingConfiguration.h"
#include "SceneFactory.h"
#include "PBSMaterialFactory.h"
#include "CommandSystem/RenderingConfigurationCommands.h"
#include "CommandSystem/CompositorCommands.h"
#include "CommandSystem/CommandAllocator.h"
#include "PingPong/RenderFrame.h"
#include <cmath>
#include <stdexcept>
namespace plagc
{
    namespace
    {
        void RequireScene(SceneHandle scene)
        {
            auto state = SceneFactory::Get().GetSceneState(scene);
            if (state != AssetState::Requested && state != AssetState::Loading && state != AssetState::Ready)
                throw std::invalid_argument("Scene unavailable");
        }
        AssetStateRef NewRequest() { return std::make_shared<std::atomic<AssetState>>(AssetState::Requested); }
    }
    RenderingConfiguration& RenderingConfiguration::Get() { static RenderingConfiguration instance; return instance; }
    void RenderingConfiguration::Initialize(RenderFrame& frame)
    { if (m_Frame) throw std::logic_error("RenderingConfiguration already initialized"); m_Frame = &frame; }
    template<typename T, typename... Args> void RenderingConfiguration::Submit(Args&&... args)
    {
        if (!m_Frame) throw std::logic_error("RenderingConfiguration not initialized");
        auto& allocator = CommandAllocator::Get(); auto* command = allocator.Allocate<T>(std::forward<Args>(args)...);
        try { if (!m_Frame->PushCommand(command)) throw std::runtime_error("Render command queue is full"); }
        catch (...) { allocator.DeAllocate(command); throw; }
    }
    AssetStateRef RenderingConfiguration::SetForwardLighting(SceneHandle scene, const ForwardLightingSettings& settings)
    { RequireScene(scene); ValidateForwardLighting(settings); auto state = NewRequest(); Submit<SetForwardLightingCommand>(scene,settings,state); return state; }
    AssetStateRef RenderingConfiguration::SetAmbientLight(SceneHandle scene, const AmbientLightProperties& s)
    {
        RequireScene(scene);
        for (float v : {s.UpperColor.R,s.UpperColor.G,s.UpperColor.B,s.LowerColor.R,s.LowerColor.G,s.LowerColor.B,s.EnvironmentScale})
            if (!std::isfinite(v) || v < 0) throw std::invalid_argument("Invalid ambient illumination");
        const auto d = s.HemisphereDirection;
        if (!std::isfinite(d.X) || !std::isfinite(d.Y) || !std::isfinite(d.Z) || !(d.X*d.X+d.Y*d.Y+d.Z*d.Z > 0)) throw std::invalid_argument("Invalid hemisphere direction");
        auto state = NewRequest(); Submit<SetAmbientLightCommand>(scene,s,state); return state;
    }
    AssetStateRef RenderingConfiguration::SetVSync(bool enabled)
    { auto state = NewRequest(); Submit<SetVSyncCommand>(enabled,state); return state; }

    AssetStateRef RenderingConfiguration::SetAreaLightShading(const AreaLightShadingSettings& s)
    { ValidateAreaLightShading(s); auto state=NewRequest(); Submit<SetAreaLightShadingCommand>(s,state); return state; }

    void RenderingConfiguration::Shutdown() noexcept
    { std::lock_guard lock(m_Mutex); m_Probes.clear(); m_Planars.clear(); m_Frame = nullptr; }
    AssetStateRef RenderingConfiguration::BuildInstantRadiosity(SceneHandle scene,const InstantRadiositySettings& s)
    { RequireScene(scene); ValidateInstantRadiosity(s); auto state=NewRequest(); Submit<GlobalIlluminationCommand>(scene,GlobalIlluminationCommand::Action::Build,s,0.0f,state); return state; }
    AssetStateRef RenderingConfiguration::BuildIrradianceVolume(SceneHandle scene,const IrradianceVolumeSettings& s)
    { RequireScene(scene); ValidateIrradianceVolume(s); auto state=NewRequest(); Submit<BuildIrradianceVolumeCommand>(scene,s,state); return state; }
    AssetStateRef RenderingConfiguration::BuildVoxelConeTracing(SceneHandle scene,const VoxelConeTracingSettings& s)
    {
        RequireScene(scene); ValidateVoxelConeTracing(s);
        for (auto h : s.Items)
        {
            auto state=SceneFactory::Get().GetItemState(scene,h);
            if (state!=AssetState::Ready && state!=AssetState::Loading && state!=AssetState::Requested)
                throw std::invalid_argument("Unknown or foreign voxel item");
        }
        auto state=NewRequest(); Submit<BuildVoxelConeTracingCommand>(scene,s,state); return state;
    }
    AssetStateRef RenderingConfiguration::UpdateVoxelLighting(SceneHandle scene)
    { RequireScene(scene); auto state=NewRequest(); Submit<UpdateVoxelLightingCommand>(scene,state); return state; }
    AssetStateRef RenderingConfiguration::BuildRasterIrradianceField(SceneHandle scene,const IrradianceFieldSettings& settings)
    {
        RequireScene(scene);
        ValidateIrradianceField(settings);
        if (settings.RasterWorkspace.empty()) throw std::invalid_argument("Raster capture workspace required");
        auto state=NewRequest();
        Submit<RasterIrradianceFieldCommand>(scene,settings,state);
        return state;
    }
    AssetStateRef RenderingConfiguration::InvalidateIrradianceField(SceneHandle scene)
    {
        RequireScene(scene);
        auto state=NewRequest();
        Submit<RasterIrradianceFieldCommand>(scene,std::nullopt,state);
        return state;
    }
    AssetStateRef RenderingConfiguration::UpdateIrradianceField(SceneHandle scene,std::uint32_t probes)
    { RequireScene(scene); if (!probes || probes>1024) throw std::invalid_argument("Invalid field update budget"); auto state=NewRequest(); Submit<UpdateIrradianceFieldCommand>(scene,probes,state); return state; }
    AssetStateRef RenderingConfiguration::RebuildGlobalIllumination(SceneHandle scene)
    { RequireScene(scene); auto state=NewRequest(); Submit<GlobalIlluminationCommand>(scene,GlobalIlluminationCommand::Action::Rebuild,InstantRadiositySettings{},0.0f,state); return state; }
    AssetStateRef RenderingConfiguration::SetGlobalIlluminationPower(SceneHandle scene,float power)
    {
        RequireScene(scene); if (!std::isfinite(power) || power<0) throw std::invalid_argument("Invalid GI power");
        auto state=NewRequest(); Submit<GlobalIlluminationCommand>(scene,GlobalIlluminationCommand::Action::Power,InstantRadiositySettings{},power,state); return state;
    }
    AssetStateRef RenderingConfiguration::ClearGlobalIllumination(SceneHandle scene)
    { RequireScene(scene); auto state=NewRequest(); Submit<GlobalIlluminationCommand>(scene,GlobalIlluminationCommand::Action::Clear,InstantRadiositySettings{},0.0f,state); return state; }
    AssetStateRef RenderingConfiguration::ConfigureReflections(SceneHandle scene,const ReflectionSettings& s)
    { RequireScene(scene); ValidateReflectionSettings(s); auto state=NewRequest(); Submit<ConfigureReflectionCommand>(scene,s,false,state); return state; }
    AssetStateRef RenderingConfiguration::ClearReflections(SceneHandle scene)
    {
        RequireScene(scene); std::lock_guard lock(m_Mutex);
        for (const auto& [id,p] : m_Probes)
            if (p.Scene==scene && p.State->load()!=AssetState::Unloaded && p.State->load()!=AssetState::Failed)
                throw std::logic_error("Destroy reflection probes before clearing reflection allocation");
        auto state=NewRequest(); Submit<ConfigureReflectionCommand>(scene,ReflectionSettings{},true,state); return state;
    }
    AssetState RenderingConfiguration::GetReflectionProbeState(ReflectionProbeHandle h) const
    {
        std::lock_guard lock(m_Mutex); auto it=m_Probes.find(h.AsSceneProbe());
        if (!h || it==m_Probes.end() || it->second.Scene!=h.GetScene()) return AssetState::Unloaded;
        auto scene=SceneFactory::Get().GetSceneState(h.GetScene());
        if (scene==AssetState::Failed || scene==AssetState::Unloaded) return AssetState::Unloaded;
        return it->second.State->load();
    }
    void RenderingConfiguration::RequireProbe(ReflectionProbeHandle h) const
    {
        auto it=m_Probes.find(h.AsSceneProbe());
        if (!h || it==m_Probes.end() || it->second.Scene!=h.GetScene()) throw std::invalid_argument("Unknown probe handle");
        RequireScene(h.GetScene()); auto state=it->second.State->load();
        if (state!=AssetState::Requested && state!=AssetState::Loading && state!=AssetState::Ready)
            throw std::invalid_argument("Reflection probe unavailable");
    }
    ReflectionProbeHandle RenderingConfiguration::CreateReflectionProbe(SceneHandle scene,const std::string& name,const ReflectionProbeSettings& s)
    {
        RequireScene(scene); ValidateReflectionProbe(s); if (name.empty()) throw std::invalid_argument("Empty probe name");
        std::lock_guard lock(m_Mutex);
        for (const auto& [id,p] : m_Probes)
            if (p.Scene==scene && p.Name==name && p.State->load()!=AssetState::Unloaded && p.State->load()!=AssetState::Failed)
                throw std::invalid_argument("Duplicate reflection probe request");
        ReflectionProbeHandle h(scene,SceneReflectionProbeHandle(NextSceneObjectIdentity())); auto state=NewRequest();
        m_Probes.emplace(h.AsSceneProbe(),ProbeRequest{scene,name,state});
        try { Submit<ReflectionProbeCommand>(h,ReflectionProbeCommand::Action::Create,name,s,true,state); }
        catch (...) { m_Probes.erase(h.AsSceneProbe()); throw; }
        return h;
    }
    AssetStateRef RenderingConfiguration::SetReflectionProbeSettings(ReflectionProbeHandle h,const ReflectionProbeSettings& s)
    { ValidateReflectionProbe(s); std::lock_guard lock(m_Mutex); RequireProbe(h); auto state=NewRequest(); Submit<ReflectionProbeCommand>(h,ReflectionProbeCommand::Action::Settings,std::string{},s,true,state); return state; }
    AssetStateRef RenderingConfiguration::SetReflectionProbeEnabled(ReflectionProbeHandle h,bool enabled)
    { std::lock_guard lock(m_Mutex); RequireProbe(h); auto state=NewRequest(); Submit<ReflectionProbeCommand>(h,ReflectionProbeCommand::Action::Enabled,std::string{},ReflectionProbeSettings{},enabled,state); return state; }
    AssetStateRef RenderingConfiguration::UpdateReflectionProbe(ReflectionProbeHandle h)
    { std::lock_guard lock(m_Mutex); RequireProbe(h); auto state=NewRequest(); Submit<ReflectionProbeCommand>(h,ReflectionProbeCommand::Action::Update,std::string{},ReflectionProbeSettings{},true,state); return state; }
    AssetStateRef RenderingConfiguration::AssignMaterialReflectionProbe(PBSMaterialHandle material,ReflectionProbeHandle probe)
    {
        auto state=PBSMaterialFactory::Get().GetState(material);
        if (!material || (state!=AssetState::Requested && state!=AssetState::Loading && state!=AssetState::Ready))
            throw std::invalid_argument("PBS material unavailable");
        std::lock_guard lock(m_Mutex); RequireProbe(probe);
        auto ticket=NewRequest(); Submit<MaterialReflectionCommand>(probe.GetScene(),material,probe.AsSceneProbe(),false,ticket); return ticket;
    }
    AssetStateRef RenderingConfiguration::ClearMaterialReflectionProbe(SceneHandle scene,PBSMaterialHandle material)
    {
        RequireScene(scene); auto state=PBSMaterialFactory::Get().GetState(material);
        if (!material || (state!=AssetState::Requested && state!=AssetState::Loading && state!=AssetState::Ready))
            throw std::invalid_argument("PBS material unavailable");
        auto ticket=NewRequest(); Submit<MaterialReflectionCommand>(scene,material,SceneReflectionProbeHandle{},true,ticket); return ticket;
    }
    void RenderingConfiguration::DestroyReflectionProbe(ReflectionProbeHandle h)
    {
        std::lock_guard lock(m_Mutex); RequireProbe(h); auto state=m_Probes.at(h.AsSceneProbe()).State;
        if (state->load()!=AssetState::Ready) throw std::invalid_argument("Probe is not ready");
        state->store(AssetState::ReleaseRequested);
        try { Submit<ReflectionProbeCommand>(h,ReflectionProbeCommand::Action::Destroy,std::string{},ReflectionProbeSettings{},false,state); }
        catch (...) { state->store(AssetState::Ready); throw; }
    }
    template<typename F> void RenderingConfiguration::SubmitPlanar(SceneHandle scene,F function,AssetStateRef state,bool release)
    { Submit<ConfigurePlanarReflectionCommand<F>>(scene,std::move(function),std::move(state),release); }

    AssetStateRef RenderingConfiguration::ConfigurePlanarReflections(SceneHandle scene,const PlanarCaptureSettings& settings)
    {
        RequireScene(scene);
        ValidatePlanarCapture(settings);
        auto state=NewRequest();
        SubmitPlanar(scene,[settings](ReflectionSystem& system) { system.ConfigurePlanar(settings); },state);
        return state;
    }
    AssetStateRef RenderingConfiguration::ClearPlanarReflections(SceneHandle scene)
    {
        RequireScene(scene);
        auto state=NewRequest();
        SubmitPlanar(scene,[](ReflectionSystem& system) { system.ClearPlanar(); },state);
        return state;
    }
    PlanarReflectionHandle RenderingConfiguration::CreatePlanarReflection(SceneHandle scene,const std::string& name,const PlanarReflectionSettings& settings)
    {
        RequireScene(scene);
        ValidatePlanarReflection(settings);
        if (name.empty()) throw std::invalid_argument("Empty planar reflection name");
        std::lock_guard lock(m_Mutex);
        for (const auto& [id,plane]:m_Planars)
            if (plane.Scene==scene && plane.Name==name && plane.State->load()!=AssetState::Unloaded &&
                plane.State->load()!=AssetState::Failed)
                throw std::invalid_argument("Duplicate planar reflection name");
        PlanarReflectionHandle h(scene,ScenePlanarReflectionHandle(NextSceneObjectIdentity()));
        auto state=NewRequest();
        m_Planars.emplace(h.AsSceneReflection(),ProbeRequest{scene,name,state});
        try {
            SubmitPlanar(scene,[h,name,settings](ReflectionSystem& system) {
                system.CreatePlanar(h.AsSceneReflection(),name,settings);
            },state);
        } catch (...) { m_Planars.erase(h.AsSceneReflection()); throw; }
        return h;
    }
    AssetState RenderingConfiguration::GetPlanarReflectionState(PlanarReflectionHandle h) const
    {
        std::lock_guard lock(m_Mutex);
        const auto it=m_Planars.find(h.AsSceneReflection());
        if (!h || it==m_Planars.end() || it->second.Scene!=h.GetScene()) return AssetState::Unloaded;
        const auto scene=SceneFactory::Get().GetSceneState(h.GetScene());
        if (scene==AssetState::Failed || scene==AssetState::Unloaded) return AssetState::Unloaded;
        return it->second.State->load();
    }
    AssetStateRef RenderingConfiguration::SetPlanarReflectionSettings(PlanarReflectionHandle h,const PlanarReflectionSettings& settings)
    {
        ValidatePlanarReflection(settings);
        const auto status=GetPlanarReflectionState(h);
        if (status!=AssetState::Ready && status!=AssetState::Requested && status!=AssetState::Loading)
            throw std::invalid_argument("Planar reflection unavailable");
        auto state=NewRequest();
        SubmitPlanar(h.GetScene(),[h,settings](ReflectionSystem& system) {
            system.GetPlanar(h.AsSceneReflection()).SetSettings(settings);
        },state);
        return state;
    }
    void RenderingConfiguration::DestroyPlanarReflection(PlanarReflectionHandle h)
    {
        RequireScene(h.GetScene());
        std::lock_guard lock(m_Mutex);
        auto it=m_Planars.find(h.AsSceneReflection());
        if (!h || it==m_Planars.end() || it->second.Scene!=h.GetScene() || it->second.State->load()!=AssetState::Ready)
            throw std::invalid_argument("Planar reflection is not ready");
        auto state=it->second.State;
        state->store(AssetState::ReleaseRequested);
        try {
            SubmitPlanar(h.GetScene(),[h](ReflectionSystem& system) { system.DestroyPlanar(h.AsSceneReflection()); },state,true);
        } catch (...) { state->store(AssetState::Ready); throw; }
    }
    AssetStateRef RenderingConfiguration::SetPlanarReceiver(SceneHandle scene,SceneItemHandle item,std::uint32_t subItem,
        LightVector3 normal,LightVector3 center,bool enabled)
    {
        RequireScene(scene);
        const auto itemState=SceneFactory::Get().GetItemState(scene,item);
        if (itemState!=AssetState::Ready && itemState!=AssetState::Requested && itemState!=AssetState::Loading)
            throw std::invalid_argument("Unknown or foreign planar receiver");
        auto state=NewRequest();
        SubmitPlanar(scene,[=](ReflectionSystem& system) {
            system.SetPlanarReceiver(item,subItem,normal,center,enabled);
        },state);
        return state;
    }
}
