#pragma once
#include "AssetHandle.h"

namespace plagc
{
    using SceneHandle = std::uint64_t;
    constexpr SceneHandle InvalidScene = 0;

    inline SceneHandle MakeSceneHandle(const std::string& name)
    {
        return MakeAssetHandle(MakeResourceKey("Scene", name, ""));
    }

    using SceneNodeHandle = std::uint64_t;
    using SceneItemHandle = std::uint64_t;
    using SceneCameraHandle = std::uint64_t;
    using SceneLightHandle = std::uint64_t;

    constexpr SceneNodeHandle InvalidSceneNode = 0;
    constexpr SceneItemHandle InvalidSceneItem = 0;
    constexpr SceneCameraHandle InvalidSceneCamera = 0;
    constexpr SceneLightHandle InvalidSceneLight = 0;

    inline SceneNodeHandle MakeSceneNodeHandle(const std::string& name) { return MakeAssetHandle(MakeResourceKey("Node", name, "")); }
    inline SceneItemHandle MakeSceneItemHandle(const std::string& name) { return MakeAssetHandle(MakeResourceKey("Item", name, "")); }
    inline SceneCameraHandle MakeSceneCameraHandle(const std::string& name) { return MakeAssetHandle(MakeResourceKey("Camera", name, "")); }
    inline SceneLightHandle MakeSceneLightHandle(const std::string& name) { return MakeAssetHandle(MakeResourceKey("Light", name, "")); }
}
