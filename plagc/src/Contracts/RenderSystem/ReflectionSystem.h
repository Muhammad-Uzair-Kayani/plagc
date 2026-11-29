#pragma once
#include "AssetManager/ReflectionHandle.h"
#include "AssetManager/MaterialHandle.h"
#include "Contracts/RenderSystem/Light.h"
#include <cmath>
#include <stdexcept>
#include <string>
namespace plagc
{
    enum class ReflectionMode { Automatic, Manual };
    struct ReflectionSettings
    {
        std::uint32_t Resolution = 128, MaxProbes = 8;
        // Empty: generate a private six-face capture workspace. Nonempty: use a
        // preloaded compatible cubemap-capture definition (externally owned).
        std::string CaptureWorkspace;
        ReflectionMode Mode = ReflectionMode::Automatic;
        // Manual PCC needs a dedicated proxy render queue and visibility bit.
        std::uint8_t ProxyRenderQueue = 250;
        std::uint32_t ProxyVisibilityMask = 0x00800000u;
    };
    struct ReflectionProbeSettings
    {
        LightVector3 Position{};
        LightVector3 InfluenceCenter{}, InfluenceHalfSize{5,5,5};
        LightVector3 CaptureCenter{}, CaptureHalfSize{5,5,5};
        LightVector3 InnerRegion{0.5f,0.5f,0.5f};
        float NearClip = 0.5f, FarClip = 100.0f;
        bool Enabled = true, Static = true;
    };
    inline void ValidateReflectionSettings(const ReflectionSettings& s)
    {
        if (s.Mode != ReflectionMode::Automatic && s.Mode != ReflectionMode::Manual)
            throw std::invalid_argument("Invalid reflection mode");
        if (s.Mode == ReflectionMode::Manual && (s.ProxyRenderQueue < 100 || !s.ProxyVisibilityMask ||
            (s.ProxyVisibilityMask & (s.ProxyVisibilityMask-1)) || (s.ProxyVisibilityMask & 0xFF000000u)))
            throw std::invalid_argument("Manual PCC requires a reserved proxy queue and one low visibility bit");
        if (s.CaptureWorkspace.starts_with("plagc.") ||
            s.Resolution < 16 || s.Resolution > 1024 || (s.Resolution & (s.Resolution - 1)) ||
            !s.MaxProbes || s.MaxProbes > 32 ||
            std::uint64_t(s.Resolution)*s.Resolution*6*s.MaxProbes*8 > 256ULL*1024*1024)
            throw std::invalid_argument("Invalid PCC reflection settings");
    }
    inline void ValidateReflectionProbe(const ReflectionProbeSettings& s)
    {
        for (auto v : {s.Position,s.InfluenceCenter,s.InfluenceHalfSize,s.CaptureCenter,s.CaptureHalfSize,s.InnerRegion})
            if (!std::isfinite(v.X) || !std::isfinite(v.Y) || !std::isfinite(v.Z))
                throw std::invalid_argument("Invalid probe vector");
        for (auto v : {s.InfluenceHalfSize,s.CaptureHalfSize})
            if (v.X <= 0 || v.Y <= 0 || v.Z <= 0) throw std::invalid_argument("Invalid probe half extent");
        for (float v : {s.InnerRegion.X,s.InnerRegion.Y,s.InnerRegion.Z})
            if (v < 0 || v > 1) throw std::invalid_argument("Invalid probe inner region");
        if (!std::isfinite(s.NearClip) || !std::isfinite(s.FarClip) || s.NearClip <= 0 || s.FarClip <= s.NearClip)
            throw std::invalid_argument("Invalid probe clipping range");
    }
    struct PlanarReflectionSettings
    {
        LightVector3 Center{};
        // Orientation as a unit quaternion. Local +Z is the reflection normal.
        float W=1.f, X=0.f, Y=0.f, Z=0.f;
        float HalfWidth=1.f, HalfHeight=1.f;
        std::uint8_t Priority=127;
    };
    struct PlanarCaptureSettings
    {
        std::uint32_t Resolution=512;
        std::uint8_t MaxActive=2;
        float MaxDistance=50.f;
    };
    inline void ValidatePlanarCapture(const PlanarCaptureSettings& s)
    {
        if (s.Resolution<32 || s.Resolution>2048 || (s.Resolution & (s.Resolution-1)) ||
            !s.MaxActive || s.MaxActive>8 || !std::isfinite(s.MaxDistance) || s.MaxDistance<=0.f)
            throw std::invalid_argument("Invalid planar capture settings");
    }
    inline void ValidatePlanarReflection(const PlanarReflectionSettings& s)
    {
        const float norm=s.W*s.W+s.X*s.X+s.Y*s.Y+s.Z*s.Z;
        if (!std::isfinite(norm) || std::abs(norm-1.f)>0.001f ||
            !std::isfinite(s.Center.X) || !std::isfinite(s.Center.Y) || !std::isfinite(s.Center.Z) ||
            !std::isfinite(s.HalfWidth) || !std::isfinite(s.HalfHeight) || s.HalfWidth<=0.f || s.HalfHeight<=0.f)
            throw std::invalid_argument("Invalid planar reflection geometry");
    }
    class PlanarReflection
    {
    public:
        virtual ~PlanarReflection() = default;
        virtual const std::string& GetName() const noexcept = 0;
        virtual PlanarReflectionSettings GetSettings() const = 0;
        virtual void SetSettings(const PlanarReflectionSettings&) = 0;
    };
    class ReflectionProbe
    {
    public:
        virtual ~ReflectionProbe() = default;
        virtual const std::string& GetName() const noexcept = 0;
        virtual ReflectionProbeSettings GetSettings() const = 0;
        virtual void SetSettings(const ReflectionProbeSettings&) = 0;
        virtual void SetEnabled(bool) = 0;
        virtual void RequestUpdate() = 0;
    };
    class ReflectionSystem
    {
    public:
        virtual ~ReflectionSystem() = default;
        virtual void ConfigurePlanar(const PlanarCaptureSettings&) { throw std::logic_error("Planar reflections unavailable"); }
        virtual void ClearPlanar() { throw std::logic_error("Planar reflections unavailable"); }
        virtual PlanarReflection& CreatePlanar(ScenePlanarReflectionHandle,const std::string&,const PlanarReflectionSettings&)
        { throw std::logic_error("Planar reflections unavailable"); }
        virtual PlanarReflection& GetPlanar(ScenePlanarReflectionHandle) { throw std::logic_error("Planar reflections unavailable"); }
        virtual void DestroyPlanar(ScenePlanarReflectionHandle) { throw std::logic_error("Planar reflections unavailable"); }
        virtual void SetPlanarReceiver(SceneItemHandle,std::uint32_t,LightVector3,LightVector3,bool)
        { throw std::logic_error("Planar reflections unavailable"); }
        virtual void Configure(const ReflectionSettings&) = 0;
        virtual void Clear() = 0;
        virtual bool IsConfigured() const noexcept = 0;
        virtual ReflectionProbe& CreateProbe(SceneReflectionProbeHandle, const std::string&, const ReflectionProbeSettings&) = 0;
        virtual ReflectionProbe& GetProbe(SceneReflectionProbeHandle) = 0;
        virtual void DestroyProbe(SceneReflectionProbeHandle) = 0;
        virtual void AssignMaterialProbe(PBSMaterialHandle, SceneReflectionProbeHandle) = 0;
        virtual void ClearMaterialProbe(PBSMaterialHandle) = 0;
    };
}
