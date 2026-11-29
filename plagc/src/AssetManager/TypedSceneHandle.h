#pragma once
#include "SceneHandle.h"
#include <cstdint>
namespace plagc
{
    class CameraHandle final
    {
    public:
        CameraHandle() = default;
        explicit operator bool() const noexcept { return m_Scene && m_Value; }
        bool operator==(const CameraHandle&) const = default;
        SceneHandle GetScene() const noexcept { return m_Scene; }
        SceneCameraHandle AsSceneCamera() const noexcept { return m_Value; }
    private:
        friend class CameraFactory;
        CameraHandle(SceneHandle scene, SceneCameraHandle value) : m_Scene(scene), m_Value(value) {}
        SceneHandle m_Scene = InvalidScene;
        SceneCameraHandle m_Value = InvalidSceneCamera;
    };
    class DirectionalLightHandle final
    {
    public:
        DirectionalLightHandle() = default;
        explicit operator bool() const noexcept { return m_Scene && m_Value; }
        bool operator==(const DirectionalLightHandle&) const = default;
        SceneHandle GetScene() const noexcept { return m_Scene; }
        SceneLightHandle AsSceneLight() const noexcept { return m_Value; }
    private:
        friend class DirectionalLightFactory;
        DirectionalLightHandle(SceneHandle scene, SceneLightHandle value) : m_Scene(scene), m_Value(value) {}
        SceneHandle m_Scene = InvalidScene;
        SceneLightHandle m_Value = InvalidSceneLight;
    };
    class PointLightHandle final
    {
    public:
        PointLightHandle() = default;
        explicit operator bool() const noexcept { return m_Scene && m_Value; }
        bool operator==(const PointLightHandle&) const = default;
        SceneHandle GetScene() const noexcept { return m_Scene; }
        SceneLightHandle AsSceneLight() const noexcept { return m_Value; }
    private:
        friend class PointLightFactory;
        PointLightHandle(SceneHandle scene, SceneLightHandle value) : m_Scene(scene), m_Value(value) {}
        SceneHandle m_Scene = InvalidScene;
        SceneLightHandle m_Value = InvalidSceneLight;
    };
    class SpotLightHandle final
    {
    public:
        SpotLightHandle() = default;
        explicit operator bool() const noexcept { return m_Scene && m_Value; }
        bool operator==(const SpotLightHandle&) const = default;
        SceneHandle GetScene() const noexcept { return m_Scene; }
        SceneLightHandle AsSceneLight() const noexcept { return m_Value; }
    private:
        friend class SpotLightFactory;
        SpotLightHandle(SceneHandle scene, SceneLightHandle value) : m_Scene(scene), m_Value(value) {}
        SceneHandle m_Scene = InvalidScene;
        SceneLightHandle m_Value = InvalidSceneLight;
    };
    class AreaLightHandle final
    {
    public:
        AreaLightHandle() = default;
        explicit operator bool() const noexcept { return m_Scene && m_Value; }
        bool operator==(const AreaLightHandle&) const = default;
        SceneHandle GetScene() const noexcept { return m_Scene; }
        SceneLightHandle AsSceneLight() const noexcept { return m_Value; }
    private:
        friend class AreaLightFactory;
        AreaLightHandle(SceneHandle scene, SceneLightHandle value) : m_Scene(scene), m_Value(value) {}
        SceneHandle m_Scene = InvalidScene;
        SceneLightHandle m_Value = InvalidSceneLight;
    };
}
