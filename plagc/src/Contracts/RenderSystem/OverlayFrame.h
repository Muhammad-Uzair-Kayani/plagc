#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace plagc
{
    struct OverlayVertex { float x, y, u, v; std::array<float,4> colour; };
    struct OverlayDraw
    {
        std::uint32_t firstIndex, count;
        std::array<float,4> clip;
        std::uint64_t texture;
    };
    struct OverlayAtlas
    {
        int width, height;
        std::vector<unsigned char> rgba;
    };
    struct OverlayFrame
    {
        static constexpr std::uint64_t FontTexture = 1;
        float width = 0, height = 0;
        std::vector<OverlayVertex> vertices;
        std::vector<std::uint32_t> indices;
        std::vector<OverlayDraw> draws;
        std::shared_ptr<const OverlayAtlas> atlas;
    };
}
