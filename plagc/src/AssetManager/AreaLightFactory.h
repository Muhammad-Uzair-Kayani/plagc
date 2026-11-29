#pragma once
#include "TypedSceneHandle.h"
#include "ResourceHandle.h"
#include "AssetState.h"
#include "Contracts/RenderSystem/Light.h"
#include <functional>
#include <string>
namespace plagc
{
    class RenderFrame;
    class AreaLightFactory final
    {
    public:
        static AreaLightFactory& Get();
        AreaLightFactory(const AreaLightFactory&) = delete;
        AreaLightFactory& operator=(const AreaLightFactory&) = delete;
        void Initialize(RenderFrame& frame);
        void Shutdown() noexcept { m_Frame = nullptr; }
        void SetWriteFrame(RenderFrame& frame) { m_Frame = &frame; }
        AreaLightHandle CreateLight(SceneHandle scene, const std::string& name, const LightColor& color = {}, float power = 1.0f, float range = 100.0f);
        void DestroyLight(AreaLightHandle handle);
        AssetState GetState(AreaLightHandle handle) const;
        AssetStateRef SetDiffuseColor(AreaLightHandle handle, const LightColor& color);
        AssetStateRef SetSpecularColor(AreaLightHandle handle, const LightColor& color);
        AssetStateRef SetPowerScale(AreaLightHandle handle, float power);
        AssetStateRef SetVisible(AreaLightHandle handle, bool enabled);
        AssetStateRef SetCastShadows(AreaLightHandle handle, bool enabled);
        AssetStateRef SetLightMask(AreaLightHandle handle, std::uint32_t mask);
        AssetStateRef SetVisibilityFlags(AreaLightHandle handle, std::uint32_t flags);
        AssetStateRef SetShadowSettings(AreaLightHandle handle, const LightShadowSettings& settings);
        AssetStateRef SetPosition(AreaLightHandle handle, float x, float y, float z);
        AssetStateRef SetAttenuation(AreaLightHandle handle, float range, float constant, float linear, float quadratic);
        AssetStateRef SetAttenuationByRadius(AreaLightHandle handle, float radius, float threshold);
        AssetStateRef SetDirection(AreaLightHandle handle, float x, float y, float z);
        AssetStateRef SetSize(AreaLightHandle handle, float width, float height);
        AssetStateRef SetDoubleSided(AreaLightHandle handle, bool enabled);
        AssetStateRef SetMode(AreaLightHandle handle, AreaLightMode mode);
        AssetStateRef SetTexture(AreaLightHandle handle, TextureHandle texture);
        AssetStateRef ClearTexture(AreaLightHandle handle);
    private:
        AreaLightFactory() = default;
        void RequireInitialized() const;
        AssetStateRef Configure(AreaLightHandle handle, std::function<void(Light&)> fn);
        RenderFrame* m_Frame = nullptr;
    };
}
