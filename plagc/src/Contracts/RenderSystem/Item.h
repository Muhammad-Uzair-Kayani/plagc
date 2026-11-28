#pragma once
#include <cstddef>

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
    };
}
