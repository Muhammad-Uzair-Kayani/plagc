#pragma once
#include "AssetManager/AssetState.h"
#include "AssetManager/SceneHandle.h"
#include "Contracts/RenderSystem/SceneManager.h"
#include <mutex>
#include <unordered_map>
namespace plagc
{
    class RenderFrame;
    class RenderingConfiguration final
    {
    public:
        static RenderingConfiguration& Get();
        RenderingConfiguration(const RenderingConfiguration&) = delete;
        RenderingConfiguration& operator=(const RenderingConfiguration&) = delete;
        void Initialize(RenderFrame& frame);
        void Shutdown() noexcept;
        void SetWriteFrame(RenderFrame& frame) { m_Frame = &frame; }
        AssetStateRef SetForwardLighting(SceneHandle scene, const ForwardLightingSettings& settings);
        AssetStateRef SetAmbientLight(SceneHandle scene, const AmbientLightProperties& settings);
        AssetStateRef SetVSync(bool enabled);
        AssetStateRef SetAreaLightShading(const AreaLightShadingSettings&);
        AssetStateRef BuildInstantRadiosity(SceneHandle, const InstantRadiositySettings& = {});
        AssetStateRef BuildIrradianceVolume(SceneHandle,const IrradianceVolumeSettings& = {});
        AssetStateRef BuildVoxelConeTracing(SceneHandle,const VoxelConeTracingSettings&);
        AssetStateRef UpdateVoxelLighting(SceneHandle);
        AssetStateRef BuildRasterIrradianceField(SceneHandle,const IrradianceFieldSettings&);
        AssetStateRef InvalidateIrradianceField(SceneHandle);
        AssetStateRef UpdateIrradianceField(SceneHandle,std::uint32_t probes=64);
        AssetStateRef RebuildGlobalIllumination(SceneHandle);
        AssetStateRef SetGlobalIlluminationPower(SceneHandle,float);
        AssetStateRef ClearGlobalIllumination(SceneHandle);
        AssetStateRef ConfigurePlanarReflections(SceneHandle,const PlanarCaptureSettings& = {});
        AssetStateRef ClearPlanarReflections(SceneHandle);
        PlanarReflectionHandle CreatePlanarReflection(SceneHandle,const std::string&,const PlanarReflectionSettings& = {});
        AssetStateRef SetPlanarReflectionSettings(PlanarReflectionHandle,const PlanarReflectionSettings&);
        void DestroyPlanarReflection(PlanarReflectionHandle);
        AssetState GetPlanarReflectionState(PlanarReflectionHandle) const;
        AssetStateRef SetPlanarReceiver(SceneHandle,SceneItemHandle,std::uint32_t subItem,LightVector3 normal={0,0,1},LightVector3 center={},bool enabled=true);
        AssetStateRef ConfigureReflections(SceneHandle,const ReflectionSettings&);
        AssetStateRef ClearReflections(SceneHandle);
        ReflectionProbeHandle CreateReflectionProbe(SceneHandle,const std::string&,const ReflectionProbeSettings& = {});
        AssetStateRef SetReflectionProbeSettings(ReflectionProbeHandle,const ReflectionProbeSettings&);
        AssetStateRef SetReflectionProbeEnabled(ReflectionProbeHandle,bool);
        AssetStateRef UpdateReflectionProbe(ReflectionProbeHandle);
        AssetStateRef AssignMaterialReflectionProbe(PBSMaterialHandle, ReflectionProbeHandle);
        AssetStateRef ClearMaterialReflectionProbe(SceneHandle, PBSMaterialHandle);
        void DestroyReflectionProbe(ReflectionProbeHandle);
        AssetState GetReflectionProbeState(ReflectionProbeHandle) const;
    private:
        RenderingConfiguration() = default;
        template<typename T, typename... Args> void Submit(Args&&... args);
        struct ProbeRequest { SceneHandle Scene; std::string Name; AssetStateRef State; };
        template<typename F> void SubmitPlanar(SceneHandle,F,AssetStateRef,bool release=false);
        void RequireProbe(ReflectionProbeHandle) const; // Caller holds m_Mutex.
        mutable std::mutex m_Mutex;
        std::unordered_map<SceneReflectionProbeHandle,ProbeRequest> m_Probes;
        std::unordered_map<ScenePlanarReflectionHandle,ProbeRequest> m_Planars;
        RenderFrame* m_Frame = nullptr;
    };
}
