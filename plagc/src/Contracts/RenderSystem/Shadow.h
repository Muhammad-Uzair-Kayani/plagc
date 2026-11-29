#pragma once
#include <cstdint>
#include <cmath>
#include <stdexcept>
#include <optional>

namespace plagc
{
    enum class ShadowFilter
    {
        PCF_2x2,
        PCF_3x3,
        PCF_4x4,
        PCF_5x5,
        PCF_6x6,
        ESM
    };

    enum class LocalShadowType { Point, Spot };
    struct LocalShadowSlot {
        LocalShadowType Type = LocalShadowType::Point;
        std::uint8_t Index = 0;
    };
    inline void ValidateLocalShadowSlot(LocalShadowSlot slot) {
        if ((slot.Type!=LocalShadowType::Point && slot.Type!=LocalShadowType::Spot) || slot.Index>=16)
            throw std::invalid_argument("Invalid local shadow slot");
    }
    struct ShadowSettings
    {
        std::uint32_t DirectionalResolution = 2048;
        std::uint32_t SpotResolution = 1024;
        std::uint32_t PointResolution = 512;
        std::uint8_t PssmSplits = 3;
        std::uint8_t MaxSpotLights = 2;
        std::uint8_t MaxPointLights = 1;
        float PssmLambda = 0.95f;
        float SplitPadding = 1.0f;
        float SplitBlend = 0.125f;
        float SplitFade = 0.313f;
        ShadowFilter Filter = ShadowFilter::PCF_3x3;
        std::uint16_t EsmK = 600;
        std::uint32_t PointCubemapResolution = 0; // 0: use PointResolution
        std::uint8_t StableSplits = 0;
        // Empty mask uses the native default (including reserved visibility bits).
        std::optional<std::uint32_t> VisibilityMask;
        float FocusedPadding = 1.5f;
        std::uint8_t FirstRenderQueue = 0, LastRenderQueue = 255;
        std::optional<float> DirectionalExtrusionDistance; // scene units; empty restores native default
        bool DebugPssmSplits = false;
        bool operator==(const ShadowSettings&) const = default;
    };
    inline void ValidateShadowSettings(const ShadowSettings& settings)
    {
        const auto valid = [](std::uint32_t n) { return n > 0 && n <= 8192; };
        const auto cube = settings.PointCubemapResolution ? settings.PointCubemapResolution : settings.PointResolution;
        if ((settings.DirectionalResolution && !valid(settings.DirectionalResolution)) ||
            (settings.MaxSpotLights && !valid(settings.SpotResolution)) ||
            (settings.MaxPointLights && (!valid(settings.PointResolution) || !valid(cube))))
            throw std::invalid_argument("Invalid shadow resolution");
        if (settings.DirectionalResolution && (settings.PssmSplits < 2 || settings.PssmSplits > 4))
            throw std::invalid_argument("PSSM requires 2 to 4 splits");
        if (settings.MaxSpotLights + settings.MaxPointLights > 16 ||
            (!settings.DirectionalResolution && !settings.MaxSpotLights && !settings.MaxPointLights))
            throw std::invalid_argument("Invalid shadow light capacity");
        if (!(settings.PssmLambda >= 0 && settings.PssmLambda <= 1) ||
            !std::isfinite(settings.SplitPadding) || settings.SplitPadding < 0 ||
            !(settings.SplitBlend >= 0 && settings.SplitBlend <= 1) ||
            !(settings.SplitFade >= 0 && settings.SplitFade <= 1))
            throw std::invalid_argument("Invalid PSSM settings");
        if (settings.StableSplits > settings.PssmSplits || (settings.StableSplits && !settings.DirectionalResolution) ||
            !std::isfinite(settings.FocusedPadding) || settings.FocusedPadding <= 0.f ||
            settings.FirstRenderQueue >= settings.LastRenderQueue)
            throw std::invalid_argument("Invalid extended shadow settings");
        if (settings.DirectionalExtrusionDistance && (!std::isfinite(*settings.DirectionalExtrusionDistance) || *settings.DirectionalExtrusionDistance<=0.f))
            throw std::invalid_argument("Invalid directional shadow extrusion distance");
        if (settings.Filter < ShadowFilter::PCF_2x2 || settings.Filter > ShadowFilter::ESM ||
            (settings.Filter == ShadowFilter::ESM && !settings.EsmK))
            throw std::invalid_argument("Invalid shadow filter or ESM K");
    }
}
