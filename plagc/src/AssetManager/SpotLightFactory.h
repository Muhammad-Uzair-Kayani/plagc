#pragma once
#include "TypedSceneHandle.h"
#include "AssetState.h"
#include "Contracts/RenderSystem/Light.h"
#include <functional>
#include <string>
namespace plagc
{
    class RenderFrame;
    class SpotLightFactory final
    {
    public:
        static SpotLightFactory& Get();
        SpotLightFactory(const SpotLightFactory&) = delete;
        SpotLightFactory& operator=(const SpotLightFactory&) = delete;
        void Initialize(RenderFrame& frame);
        void Shutdown() noexcept { m_Frame = nullptr; }
        void SetWriteFrame(RenderFrame& frame) { m_Frame = &frame; }
        SpotLightHandle CreateLight(SceneHandle scene, const std::string& name, const LightColor& color = {}, float power = 1.0f, float range = 100.0f);
        void DestroyLight(SpotLightHandle handle);
        AssetState GetState(SpotLightHandle handle) const;
        AssetStateRef SetDiffuseColor(SpotLightHandle handle, const LightColor& color);
        AssetStateRef SetSpecularColor(SpotLightHandle handle, const LightColor& color);
        AssetStateRef SetPowerScale(SpotLightHandle handle, float power);
        AssetStateRef SetVisible(SpotLightHandle handle, bool enabled);
        AssetStateRef SetCastShadows(SpotLightHandle handle, bool enabled);
        AssetStateRef SetLightMask(SpotLightHandle handle, std::uint32_t mask);
        AssetStateRef SetVisibilityFlags(SpotLightHandle handle, std::uint32_t flags);
        AssetStateRef SetShadowSettings(SpotLightHandle handle, const LightShadowSettings& settings);
        AssetStateRef SetPosition(SpotLightHandle handle, float x, float y, float z);
        AssetStateRef SetAttenuation(SpotLightHandle handle, float range, float constant, float linear, float quadratic);
        AssetStateRef SetAttenuationByRadius(SpotLightHandle handle, float radius, float threshold);
        AssetStateRef SetDirection(SpotLightHandle handle, float x, float y, float z);
        AssetStateRef SetSpotlightRange(SpotLightHandle handle, float inner, float outer, float falloff);
    private:
        SpotLightFactory() = default;
        void RequireInitialized() const;
        AssetStateRef Configure(SpotLightHandle handle, std::function<void(Light&)> fn);
        RenderFrame* m_Frame = nullptr;
    };
}
