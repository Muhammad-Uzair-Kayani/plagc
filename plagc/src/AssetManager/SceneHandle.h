#pragma once
#include "AssetHandle.h"
#include <atomic>
#include <limits>
#include <stdexcept>
#include <functional>

namespace plagc
{
    // Distinct value types even at the legacy SceneFactory/ECS boundary.
    template<typename Tag> struct SceneIdentity
    {
        std::uint64_t Value = 0;
        constexpr SceneIdentity() noexcept = default;
        explicit constexpr SceneIdentity(std::uint64_t value) noexcept : Value(value) {}
        explicit constexpr operator bool() const noexcept { return Value != 0; }
        constexpr bool operator==(const SceneIdentity&) const noexcept = default;
    };
    struct SceneTag;
    using SceneHandle = SceneIdentity<SceneTag>;
    inline constexpr SceneHandle InvalidScene{};
    struct SceneNodeTag;
    using SceneNodeHandle = SceneIdentity<SceneNodeTag>;
    inline constexpr SceneNodeHandle InvalidSceneNode{};
    struct SceneItemTag;
    using SceneItemHandle = SceneIdentity<SceneItemTag>;
    inline constexpr SceneItemHandle InvalidSceneItem{};
    struct SceneCameraTag;
    using SceneCameraHandle = SceneIdentity<SceneCameraTag>;
    inline constexpr SceneCameraHandle InvalidSceneCamera{};
    struct SceneLightTag;
    using SceneLightHandle = SceneIdentity<SceneLightTag>;
    inline constexpr SceneLightHandle InvalidSceneLight{};

    // IDs are allocated by the client-side scene registry and never reused.
    inline std::uint64_t NextSceneObjectIdentity()
    {
        static std::atomic<std::uint64_t> next{1};
        auto id = next.load(std::memory_order_relaxed);
        do { if (id == (std::numeric_limits<std::uint64_t>::max)()) throw std::overflow_error("Scene object identities exhausted"); }
        while (!next.compare_exchange_weak(id, id + 1, std::memory_order_relaxed));
        return id;
    }
}
namespace std
{
    template<typename Tag> struct hash<plagc::SceneIdentity<Tag>>
    {
        size_t operator()(plagc::SceneIdentity<Tag> h) const noexcept { return hash<uint64_t>{}(h.Value); }
    };
}
