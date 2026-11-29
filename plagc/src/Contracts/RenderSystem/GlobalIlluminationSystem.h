#pragma once
#include <cstdint>
#include <cmath>
#include <stdexcept>
#include <vector>
#include <optional>
#include <string>
#include <unordered_set>
#include "AssetManager/SceneHandle.h"
#include "Contracts/RenderSystem/Light.h"
namespace plagc
{
    enum class GlobalIlluminationMode { None, InstantRadiosity, IrradianceVolume, VoxelConeTracing, IrradianceField };
    struct InstantRadiositySettings
    {
        std::uint32_t Rays = 128, Bounces = 1;
        float CellSize = 1.0f, PowerBoost = 1.0f, MaxRange = 8.0f;
        float SurvivingRayFraction = 0.5f;
        bool UseTextures = false;
        std::uint32_t VisibilityMask = 0xFFFFFFFFu, LightMask = 0xFFFFFFFFu;
        std::uint8_t FirstRenderQueue = 0, LastRenderQueue = 100;
    };
    inline void ValidateInstantRadiosity(const InstantRadiositySettings& s)
    {
        if (!s.Rays || s.Rays > 8192 || s.Bounces > 4 || s.FirstRenderQueue >= s.LastRenderQueue ||
            !std::isfinite(s.CellSize) || s.CellSize <= 0 || !std::isfinite(s.PowerBoost) || s.PowerBoost < 0 ||
            !std::isfinite(s.MaxRange) || s.MaxRange <= 0 || !std::isfinite(s.SurvivingRayFraction) ||
            s.SurvivingRayFraction <= 0 || s.SurvivingRayFraction > 1)
            throw std::invalid_argument("Invalid Instant Radiosity settings");
    }
    struct IrradianceVolumeSettings
    {
        InstantRadiositySettings Radiosity;
        LightVector3 CellSize{1,1,1};
        bool FadeAttenuation = true;
        float Power = 1.0f;
    };
    inline void ValidateIrradianceVolume(const IrradianceVolumeSettings& s)
    {
        ValidateInstantRadiosity(s.Radiosity);
        for (float v : {s.CellSize.X,s.CellSize.Y,s.CellSize.Z})
            if (!std::isfinite(v) || v <= 0) throw std::invalid_argument("Invalid irradiance cell size");
        if (!std::isfinite(s.Power) || s.Power < 0) throw std::invalid_argument("Invalid irradiance power");
    }
    struct IrradianceFieldSettings
    {
        std::uint32_t ProbesX=8, ProbesY=4, ProbesZ=8;
        std::uint8_t DepthResolution=8, IrradianceResolution=4;
        std::uint16_t RaysPerPixel=4;
        std::uint32_t ProbesPerFrame=0; // 0: explicit updates; otherwise advance field on active scene frames.
        LightVector3 Origin{-5,-2,-5}, Size{10,4,10};
        // An Ogre raster capture workspace with color and depth cubemap outputs.
        // Empty selects VCT as the field source when used with VoxelConeTracingSettings.
        std::string RasterWorkspace;
        float CaptureNear=0.05f, CaptureFar=100.f;
    };
    inline void ValidateIrradianceField(const IrradianceFieldSettings& s)
    {
        if (!std::isfinite(s.CaptureNear) || !std::isfinite(s.CaptureFar) ||
            s.CaptureNear<=0.f || s.CaptureFar<=s.CaptureNear)
            throw std::invalid_argument("Invalid irradiance capture clipping range");
        for (auto v : {s.ProbesX,s.ProbesY,s.ProbesZ})
            if (v<2 || v>32 || (v&(v-1))) throw std::invalid_argument("Invalid field probe dimensions");
        if (std::uint64_t(s.ProbesX)*s.ProbesY*s.ProbesZ>1024 || s.ProbesPerFrame>1024 ||
            (s.DepthResolution!=8 && s.DepthResolution!=16) ||
            (s.IrradianceResolution!=4 && s.IrradianceResolution!=8) ||
            s.DepthResolution<s.IrradianceResolution ||
            (s.RaysPerPixel!=1 && s.RaysPerPixel!=4)) throw std::invalid_argument("Invalid irradiance field quality");
        for (float v : {s.Origin.X,s.Origin.Y,s.Origin.Z}) if (!std::isfinite(v)) throw std::invalid_argument("Invalid irradiance field origin");
        for (float v : {s.Size.X,s.Size.Y,s.Size.Z}) if (!std::isfinite(v) || v<=0) throw std::invalid_argument("Invalid irradiance field size");
    }
    struct VoxelConeTracingSettings
    {
        std::vector<SceneItemHandle> Items;
        std::uint32_t Resolution = 64, Bounces = 1;
        bool Anisotropic = true, CompressGeometry = false;
        bool AutoRegion = true;
        LightVector3 RegionCenter{}, RegionHalfSize{10,10,10};
        LightColor SkyColor{0,0,0}, GroundColor{0,0,0};
        std::optional<IrradianceFieldSettings> Field; // Optional VCT-sourced diffuse probe field.
        float Power = 1.0f, ThinWallCounter = 1.0f;
    };
    inline void ValidateVoxelConeTracing(const VoxelConeTracingSettings& s)
    {
        if (s.Items.empty() || s.Items.size() > 65536 || s.Resolution < 16 || s.Resolution > 128 ||
            (s.Resolution & (s.Resolution-1)) || s.Bounces > 4 ||
            !std::isfinite(s.Power) || s.Power <= 0 || !std::isfinite(s.ThinWallCounter) || s.ThinWallCounter <= 0)
            throw std::invalid_argument("Invalid voxel GI settings");
        if (s.Field) ValidateIrradianceField(*s.Field);
        std::unordered_set<SceneItemHandle> ids;
        for (auto h : s.Items) if (!h || !ids.insert(h).second) throw std::invalid_argument("Invalid or duplicate voxel item");
        for (float v : {s.RegionCenter.X,s.RegionCenter.Y,s.RegionCenter.Z})
            if (!std::isfinite(v)) throw std::invalid_argument("Invalid voxel center");
        for (float v : {s.RegionHalfSize.X,s.RegionHalfSize.Y,s.RegionHalfSize.Z})
            if (!std::isfinite(v) || v <= 0) throw std::invalid_argument("Invalid voxel region");
        for (float v : {s.SkyColor.R,s.SkyColor.G,s.SkyColor.B,s.GroundColor.R,s.GroundColor.G,s.GroundColor.B})
            if (!std::isfinite(v) || v < 0) throw std::invalid_argument("Invalid voxel ambient color");
    }
    class GlobalIlluminationSystem
    {
    public:
        virtual ~GlobalIlluminationSystem() = default;
        virtual void BuildInstantRadiosity(const InstantRadiositySettings&) = 0;
        virtual void BuildIrradianceVolume(const IrradianceVolumeSettings&) = 0;
        virtual void BuildRasterIrradianceField(const IrradianceFieldSettings&)
        { throw std::logic_error("Raster irradiance field unavailable"); }
        virtual void InvalidateIrradianceField() { throw std::logic_error("Irradiance field unavailable"); }
        virtual void BuildVoxelConeTracing(const VoxelConeTracingSettings&) = 0;
        virtual void UpdateVoxelLighting() = 0;
        virtual void UpdateIrradianceField(std::uint32_t probes) = 0;
        virtual GlobalIlluminationMode GetMode() const noexcept = 0;
        virtual void Rebuild() = 0;
        virtual void SetPower(float) = 0;
        virtual void Clear() = 0;
        virtual bool IsBuilt() const noexcept = 0;
        virtual InstantRadiositySettings GetSettings() const = 0;
    };
}
