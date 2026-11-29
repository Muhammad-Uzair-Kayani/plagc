#pragma once
#include "Contracts/RenderSystem/Material.h"
#include <atomic>
#include <limits>
namespace plagc
{
    struct PBSMaterialHandle
    {
        MaterialHandle Value = InvalidMaterial;
        explicit operator bool() const noexcept { return Value != InvalidMaterial; }
        bool operator==(const PBSMaterialHandle&) const = default;
        MaterialHandle AsMaterial() const noexcept { return Value; }
    };
    struct UnlitMaterialHandle
    {
        MaterialHandle Value = InvalidMaterial;
        explicit operator bool() const noexcept { return Value != InvalidMaterial; }
        bool operator==(const UnlitMaterialHandle&) const = default;
        MaterialHandle AsMaterial() const noexcept { return Value; }
    };
    inline MaterialHandle NextMaterialIdentity()
    {
        static std::atomic<MaterialHandle> next{std::uint64_t{1} << 63};
        auto value = next.load(std::memory_order_relaxed);
        do { if (value == (std::numeric_limits<MaterialHandle>::max)()) throw std::overflow_error("Material identities exhausted"); }
        while (!next.compare_exchange_weak(value,value+1,std::memory_order_relaxed));
        return value;
    }
}
