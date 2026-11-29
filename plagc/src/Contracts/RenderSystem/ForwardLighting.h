#pragma once
#include <cstdint>
#include <cmath>
#include <stdexcept>
namespace plagc
{
    enum class ForwardLightingMode { Disabled, Forward3D, ForwardClustered };
    struct ForwardLightingSettings
    {
        ForwardLightingMode Mode = ForwardLightingMode::ForwardClustered;
        std::uint32_t Width = 16, Height = 8, DepthSlices = 24;
        std::uint32_t LightsPerCell = 64, DecalsPerCell = 8, ProbesPerCell = 4;
        float MinDistance = 1.0f, MaxDistance = 500.0f;
    };
    inline void ValidateForwardLighting(const ForwardLightingSettings& s)
    {
        if (s.Mode == ForwardLightingMode::Disabled) return;
        if (s.Mode != ForwardLightingMode::Forward3D && s.Mode != ForwardLightingMode::ForwardClustered) throw std::invalid_argument("Unknown forward lighting mode");
        if (!s.Width || !s.Height || !s.DepthSlices || !s.LightsPerCell ||
            s.Width > 128 || s.Height > 128 || s.DepthSlices > 64 || s.LightsPerCell > 256 ||
            s.DecalsPerCell > 256 || s.ProbesPerCell > 256 ||
            !std::isfinite(s.MinDistance) || !std::isfinite(s.MaxDistance) || s.MinDistance <= 0 || s.MaxDistance <= s.MinDistance)
            throw std::invalid_argument("Invalid forward lighting settings");
        // Forward3D doubles each horizontal dimension for each slice.
        if (s.Mode == ForwardLightingMode::Forward3D && s.DepthSlices > 8) throw std::invalid_argument("Forward3D depth slices exceed PLAGC safety limit");
        std::uint64_t cells = std::uint64_t(s.Width) * s.Height * s.DepthSlices;
        if (s.Mode == ForwardLightingMode::Forward3D) cells = std::uint64_t(s.Width) * s.Height * ((std::uint64_t{1} << (s.DepthSlices * 2)) - 1) / 3;
        if (cells * (s.LightsPerCell + s.DecalsPerCell + s.ProbesPerCell + 8ULL) > 32ULL * 1024 * 1024) throw std::invalid_argument("Forward lighting grid exceeds PLAGC safety limit");
    }
}
