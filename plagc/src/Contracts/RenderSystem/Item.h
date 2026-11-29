#pragma once
#include <cstddef>
#include <cstdint>

namespace plagc
{
    class Material;

    class Item
    {
    public:
        virtual ~Item() = default;
        virtual void SetMaterial(Material& material) = 0;
        virtual void SetSubMaterial(std::size_t subItemIndex, Material& material) = 0;
        virtual void SetCastShadows(bool enabled) = 0;
        virtual bool GetCastShadows() const = 0;
        virtual void SetVisible(bool visible) = 0;
        virtual void SetVisibilityFlags(std::uint32_t flags) = 0;
        virtual void SetLightMask(std::uint32_t mask) = 0;
        virtual void SetRenderQueueGroup(std::uint8_t group) = 0;
        virtual void SetRenderQueueSubGroup(std::uint8_t group) = 0;
        virtual void SetRenderingDistance(float distance) = 0;

    };
}
