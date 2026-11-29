#pragma once
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include "AssetManager/ResourceHandle.h"
namespace plagc
{
    enum class ExposureMode { Manual, Automatic };
    enum class ToneMappingOperator { Linear, Reinhard, ACESApproximation };
    struct BloomSettings
    {
        bool Enabled = true;
        float Threshold = 1.0f, SoftKnee = 0.5f, Intensity = 0.15f, Radius = 1.0f;
        bool operator==(const BloomSettings&) const = default;
    };
    // Depth-reconstructed screen-space AO; radius and bias are in scene units.
    struct SSAOSettings
    {
        bool Enabled = false;
        float Radius = 1.0f, Intensity = 1.0f, Bias = 0.025f;
        std::uint32_t SampleCount = 16;
        bool operator==(const SSAOSettings&) const = default;
    };
    inline void ValidateSSAOSettings(const SSAOSettings& s)
    {
        if (!std::isfinite(s.Radius) || s.Radius < 0.001f || s.Radius > 1000.f ||
            !std::isfinite(s.Intensity) || s.Intensity < 0.f || s.Intensity > 4.f ||
            !std::isfinite(s.Bias) || s.Bias < 0.f || s.Bias >= s.Radius ||
            s.SampleCount < 4 || s.SampleCount > 32)
            throw std::invalid_argument("Invalid SSAO settings");
    }
    // Experimental depth-only SSR, without a material reflectivity buffer.
    struct SSRSettings
    {
        bool Enabled = false;
        float MaxDistance = 20.f, Thickness = 0.15f, Intensity = 0.15f;
        float SurfaceBias = 0.03f, EdgeFade = 0.08f;
        std::uint32_t MaxSteps = 48;
        bool operator==(const SSRSettings&) const = default;
    };
    inline void ValidateSSRSettings(const SSRSettings& s)
    {
        const auto in=[](float v,float lo,float hi){return std::isfinite(v)&&v>=lo&&v<=hi;};
        if (!in(s.MaxDistance,0.01f,1000.f) || !in(s.Thickness,0.001f,10.f) ||
            !in(s.SurfaceBias,0.001f,10.f) || s.SurfaceBias>=s.MaxDistance ||
            s.Thickness>=s.MaxDistance || !in(s.Intensity,0.f,1.f) ||
            !in(s.EdgeFade,0.001f,0.5f) || s.MaxSteps<8 || s.MaxSteps>96)
            throw std::invalid_argument("Invalid SSR settings");
    }
    enum class AntiAliasingMode { None, FXAA, SMAA };
    enum class SpatialUpscalingMode { Bilinear, Bicubic, SharpenedBicubic };
    struct AntiAliasingSettings
    {
        AntiAliasingMode Mode = AntiAliasingMode::None;
        float EdgeThreshold = 0.125f;
        float MinEdgeThreshold = 0.0312f;
        bool operator==(const AntiAliasingSettings&) const = default;
    };
    inline void ValidateAntiAliasingSettings(const AntiAliasingSettings& s)
    {
        if ((s.Mode != AntiAliasingMode::None && s.Mode != AntiAliasingMode::FXAA && s.Mode != AntiAliasingMode::SMAA) ||
            !std::isfinite(s.EdgeThreshold) || s.EdgeThreshold < 0.03125f || s.EdgeThreshold > 0.5f ||
            !std::isfinite(s.MinEdgeThreshold) || s.MinEdgeThreshold < 0.001f || s.MinEdgeThreshold > 0.25f)
            throw std::invalid_argument("Invalid anti-aliasing settings");
    }
    // Cinematic filters; zero strengths and disabled depth of field are identity operations.
    struct CinematicSettings
    {
        bool DepthOfField = false;
        float FocusDistance = 10.f, FocalRange = 5.f, MaxBlurRadius = 4.f;
        float Saturation = 1.f, Contrast = 1.f, Brightness = 0.f;
        float Temperature = 0.f, Tint = 0.f;
        float Vignette = 0.f, FilmGrain = 0.f, ChromaticAberration = 0.f;
        float Sharpening = 0.f, LensDistortion = 0.f;
        bool CameraMotionBlur = false;
        float MotionStrength = 0.5f, MaxMotionPixels = 16.f;
        float GaussianBlurRadius = 0.f, RadialBlurStrength = 0.f;
        TextureHandle ColorLUT;
        std::uint32_t LUTSize = 16;
        float LUTStrength = 1.f;
        // Zero disables the corresponding automatic cut detector.
        float CameraCutDistance = 0.f, CameraCutAngleDegrees = 0.f;
        bool operator==(const CinematicSettings&) const = default;
    };
    inline void ValidateCinematicSettings(const CinematicSettings& s)
    {
        const auto in=[](float v,float lo,float hi){return std::isfinite(v)&&v>=lo&&v<=hi;};
        if (!in(s.FocusDistance,0.001f,100000.f) || !in(s.FocalRange,0.001f,100000.f) ||
            !in(s.MaxBlurRadius,0.f,16.f) || !in(s.Saturation,0.f,2.f) || !in(s.Contrast,0.f,2.f) ||
            !in(s.Brightness,-1.f,1.f) || !in(s.Temperature,-1.f,1.f) || !in(s.Tint,-1.f,1.f) ||
            !in(s.Vignette,0.f,1.f) || !in(s.FilmGrain,0.f,1.f) || !in(s.ChromaticAberration,0.f,8.f) ||
            !in(s.Sharpening,0.f,1.f) || !in(s.LensDistortion,-0.2f,0.2f) ||
            !in(s.MotionStrength,0.f,1.f) || !in(s.MaxMotionPixels,0.f,64.f) ||
            !in(s.GaussianBlurRadius,0.f,12.f) || !in(s.RadialBlurStrength,0.f,0.25f) ||
            !in(s.CameraCutDistance,0.f,100000.f) || !in(s.CameraCutAngleDegrees,0.f,180.f) ||
            s.LUTSize<2 || s.LUTSize>64 || !in(s.LUTStrength,0.f,1.f))
            throw std::invalid_argument("Invalid cinematic settings");
    }
    struct HDRSettings
    {
        ExposureMode Exposure = ExposureMode::Manual;
        float ExposureEV = 0.0f, MinAutoEV = -4.0f, MaxAutoEV = 4.0f;
        ToneMappingOperator ToneMapping = ToneMappingOperator::ACESApproximation;
        BloomSettings Bloom;
        bool TemporalAdaptation = false;
        float AdaptationUp = 3.0f, AdaptationDown = 1.0f; // EV response rates, 1/s
        SSAOSettings SSAO;
        SSRSettings SSR;
        AntiAliasingSettings AntiAliasing;
        SpatialUpscalingMode Upscaling = SpatialUpscalingMode::Bilinear;
        CinematicSettings Cinematic;
        float UpscaleSharpness = 0.25f;
        bool operator==(const HDRSettings&) const = default;
    };
    inline void ValidateHDRSettings(const HDRSettings& s)
    {
        ValidateSSAOSettings(s.SSAO);
        ValidateSSRSettings(s.SSR);
        ValidateAntiAliasingSettings(s.AntiAliasing);
        ValidateCinematicSettings(s.Cinematic);
        if (s.Upscaling != SpatialUpscalingMode::Bilinear && s.Upscaling != SpatialUpscalingMode::Bicubic && s.Upscaling != SpatialUpscalingMode::SharpenedBicubic)
            throw std::invalid_argument("Invalid spatial upscaling mode");
        const auto in = [](float v,float lo,float hi) { return std::isfinite(v) && v>=lo && v<=hi; };
        if ((s.Exposure!=ExposureMode::Manual && s.Exposure!=ExposureMode::Automatic) ||
            s.ToneMapping<ToneMappingOperator::Linear || s.ToneMapping>ToneMappingOperator::ACESApproximation ||
            !in(s.ExposureEV,-16,16) || !in(s.MinAutoEV,-16,16) || !in(s.MaxAutoEV,-16,16) || s.MinAutoEV>s.MaxAutoEV ||
            !in(s.UpscaleSharpness,0.f,1.f) || !in(s.AdaptationUp,0.01f,100.f) || !in(s.AdaptationDown,0.01f,100.f) ||
            !in(s.Bloom.Threshold,0,65504) || !in(s.Bloom.SoftKnee,0,1) || !in(s.Bloom.Intensity,0,16) || !in(s.Bloom.Radius,0,8))
            throw std::invalid_argument("Invalid HDR or bloom settings");
    }
}
