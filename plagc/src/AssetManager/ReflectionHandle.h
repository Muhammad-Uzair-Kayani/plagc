#pragma once
#include "SceneHandle.h"
namespace plagc
{
    struct ReflectionProbeTag;
    using SceneReflectionProbeHandle = SceneIdentity<ReflectionProbeTag>;
    class ReflectionProbeHandle final
    {
    public:
        ReflectionProbeHandle() = default;
        explicit operator bool() const noexcept { return m_Scene && m_Value; }
        bool operator==(const ReflectionProbeHandle&) const = default;
        SceneHandle GetScene() const noexcept { return m_Scene; }
        SceneReflectionProbeHandle AsSceneProbe() const noexcept { return m_Value; }
    private:
        friend class RenderingConfiguration;
        ReflectionProbeHandle(SceneHandle scene, SceneReflectionProbeHandle value) : m_Scene(scene), m_Value(value) {}
        SceneHandle m_Scene;
        SceneReflectionProbeHandle m_Value;
    };
    struct PlanarReflectionTag;
    using ScenePlanarReflectionHandle = SceneIdentity<PlanarReflectionTag>;
    class PlanarReflectionHandle final
    {
    public:
        PlanarReflectionHandle() = default;
        explicit operator bool() const noexcept { return m_Scene && m_Value; }
        bool operator==(const PlanarReflectionHandle&) const = default;
        SceneHandle GetScene() const noexcept { return m_Scene; }
        ScenePlanarReflectionHandle AsSceneReflection() const noexcept { return m_Value; }
    private:
        friend class RenderingConfiguration;
        PlanarReflectionHandle(SceneHandle scene, ScenePlanarReflectionHandle value) : m_Scene(scene), m_Value(value) {}
        SceneHandle m_Scene;
        ScenePlanarReflectionHandle m_Value;
    };
}
