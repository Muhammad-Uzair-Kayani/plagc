#pragma once
#include <cstdint>
#include <atomic>
#include <stdexcept>
namespace plagc
{
    // Never recycle compositor identities during the process lifetime.
    struct PipelineHandle { std::uint64_t Value = 0; explicit operator bool() const noexcept { return Value != 0; } bool operator==(const PipelineHandle&) const = default; };
    struct WorkspaceHandle { std::uint64_t Value = 0; explicit operator bool() const noexcept { return Value != 0; } bool operator==(const WorkspaceHandle&) const = default; };
    inline std::uint64_t NextCompositorIdentity()
    {
        static std::atomic<std::uint64_t> next{1};
        auto value = next.load(std::memory_order_relaxed);
        do { if (value == UINT64_MAX) throw std::overflow_error("Compositor identity exhausted"); }
        while (!next.compare_exchange_weak(value, value + 1, std::memory_order_relaxed));
        return value;
    }
}
