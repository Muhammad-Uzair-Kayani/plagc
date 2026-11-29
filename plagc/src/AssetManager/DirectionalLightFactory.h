#pragma once
#include "TypedSceneHandle.h"
#include "AssetState.h"
#include "Contracts/RenderSystem/Light.h"
#include <functional>
#include <string>
namespace plagc
{
    class RenderFrame;
    class DirectionalLightFactory final
    {
    public:
        static DirectionalLightFactory& Get();
        DirectionalLightFactory(const DirectionalLightFactory&) = delete;
        DirectionalLightFactory& operator=(const DirectionalLightFactory&) = delete;
        void Initialize(RenderFrame& frame);
        void Shutdown() noexcept { m_Frame = nullptr; }
        void SetWriteFrame(RenderFrame& frame) { m_Frame = &frame; }
        DirectionalLightHandle CreateLight(SceneHandle scene, const std::string& name, const LightColor& color = {}, float power = 1.0f);
        void DestroyLight(DirectionalLightHandle handle);
        AssetState GetState(DirectionalLightHandle handle) const;
        AssetStateRef SetDiffuseColor(DirectionalLightHandle handle, const LightColor& color);
        AssetStateRef SetSpecularColor(DirectionalLightHandle handle, const LightColor& color);
        AssetStateRef SetPowerScale(DirectionalLightHandle handle, float power);
        AssetStateRef SetVisible(DirectionalLightHandle handle, bool enabled);
        AssetStateRef SetCastShadows(DirectionalLightHandle handle, bool enabled);
        AssetStateRef SetLightMask(DirectionalLightHandle handle, std::uint32_t mask);
        AssetStateRef SetVisibilityFlags(DirectionalLightHandle handle, std::uint32_t flags);
        AssetStateRef SetShadowSettings(DirectionalLightHandle handle, const LightShadowSettings& settings);
        AssetStateRef SetDirection(DirectionalLightHandle handle, float x, float y, float z);
    private:
        DirectionalLightFactory() = default;
        void RequireInitialized() const;
        AssetStateRef Configure(DirectionalLightHandle handle, std::function<void(Light&)> fn);
        RenderFrame* m_Frame = nullptr;
    };
}
