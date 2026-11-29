#pragma once
#include "TypedSceneHandle.h"
#include "AssetState.h"
#include "Contracts/RenderSystem/Light.h"
#include <functional>
#include <string>
namespace plagc
{
    class RenderFrame;
    class PointLightFactory final
    {
    public:
        static PointLightFactory& Get();
        PointLightFactory(const PointLightFactory&) = delete;
        PointLightFactory& operator=(const PointLightFactory&) = delete;
        void Initialize(RenderFrame& frame);
        void Shutdown() noexcept { m_Frame = nullptr; }
        void SetWriteFrame(RenderFrame& frame) { m_Frame = &frame; }
        PointLightHandle CreateLight(SceneHandle scene, const std::string& name, const LightColor& color = {}, float power = 1.0f, float range = 100.0f);
        void DestroyLight(PointLightHandle handle);
        AssetState GetState(PointLightHandle handle) const;
        AssetStateRef SetDiffuseColor(PointLightHandle handle, const LightColor& color);
        AssetStateRef SetSpecularColor(PointLightHandle handle, const LightColor& color);
        AssetStateRef SetPowerScale(PointLightHandle handle, float power);
        AssetStateRef SetVisible(PointLightHandle handle, bool enabled);
        AssetStateRef SetCastShadows(PointLightHandle handle, bool enabled);
        AssetStateRef SetLightMask(PointLightHandle handle, std::uint32_t mask);
        AssetStateRef SetVisibilityFlags(PointLightHandle handle, std::uint32_t flags);
        AssetStateRef SetShadowSettings(PointLightHandle handle, const LightShadowSettings& settings);
        AssetStateRef SetPosition(PointLightHandle handle, float x, float y, float z);
        AssetStateRef SetAttenuation(PointLightHandle handle, float range, float constant, float linear, float quadratic);
        AssetStateRef SetAttenuationByRadius(PointLightHandle handle, float radius, float threshold);
    private:
        PointLightFactory() = default;
        void RequireInitialized() const;
        AssetStateRef Configure(PointLightHandle handle, std::function<void(Light&)> fn);
        RenderFrame* m_Frame = nullptr;
    };
}
