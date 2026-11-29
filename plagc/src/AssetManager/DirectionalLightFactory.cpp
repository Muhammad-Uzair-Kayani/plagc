#include "pch.h"
#include "DirectionalLightFactory.h"
#include "SceneFactory.h"
#include "RenderingValidation.h"
namespace plagc
{
    using namespace RenderingValidation;
    DirectionalLightFactory& DirectionalLightFactory::Get() { static DirectionalLightFactory instance; return instance; }
    void DirectionalLightFactory::Initialize(RenderFrame& frame) { if (m_Frame) throw std::logic_error("Factory already initialized"); m_Frame = &frame; }
    void DirectionalLightFactory::RequireInitialized() const { if (!m_Frame || SceneFactory::Get().m_WriteFrame != m_Frame) throw std::logic_error("Factory not initialized or frame not synchronized"); }
    DirectionalLightHandle DirectionalLightFactory::CreateLight(SceneHandle scene, const std::string& name, const LightColor& color, float power)
    { RequireInitialized(); return DirectionalLightHandle(scene,SceneFactory::Get().CreateLightRequest(scene,name,LightType::Directional,color,power,0.0f)); }
    void DirectionalLightFactory::DestroyLight(DirectionalLightHandle h)
    { RequireInitialized(); SceneFactory::Get().DestroyTypedLight(h.GetScene(),h.AsSceneLight(),LightType::Directional); }
    AssetState DirectionalLightFactory::GetState(DirectionalLightHandle h) const
    { RequireInitialized(); return SceneFactory::Get().GetTypedLightState(h.GetScene(),h.AsSceneLight(),LightType::Directional); }
    AssetStateRef DirectionalLightFactory::Configure(DirectionalLightHandle h, std::function<void(Light&)> fn)
    { RequireInitialized(); return SceneFactory::Get().ConfigureLight(h.GetScene(),h.AsSceneLight(),LightType::Directional,std::move(fn)); }
    AssetStateRef DirectionalLightFactory::SetDiffuseColor(DirectionalLightHandle h, const LightColor& color)
    { NonNegative({color.R,color.G,color.B}); return Configure(h,[color](Light& light) { NonNegative({color.R,color.G,color.B}); auto& v = dynamic_cast<DirectionalLight&>(light); v.SetDiffuseColor(color); }); }
    AssetStateRef DirectionalLightFactory::SetSpecularColor(DirectionalLightHandle h, const LightColor& color)
    { NonNegative({color.R,color.G,color.B}); return Configure(h,[color](Light& light) { NonNegative({color.R,color.G,color.B}); auto& v = dynamic_cast<DirectionalLight&>(light); v.SetSpecularColor(color); }); }
    AssetStateRef DirectionalLightFactory::SetPowerScale(DirectionalLightHandle h, float power)
    { NonNegative({power}); return Configure(h,[power](Light& light) { NonNegative({power}); auto& v = dynamic_cast<DirectionalLight&>(light); v.SetPowerScale(power); }); }
    AssetStateRef DirectionalLightFactory::SetVisible(DirectionalLightHandle h, bool enabled)
    {  return Configure(h,[enabled](Light& light) { auto& v = dynamic_cast<DirectionalLight&>(light); v.SetVisible(enabled); }); }
    AssetStateRef DirectionalLightFactory::SetCastShadows(DirectionalLightHandle h, bool enabled)
    {  return Configure(h,[enabled](Light& light) { auto& v = dynamic_cast<DirectionalLight&>(light); v.SetCastShadows(enabled); }); }
    AssetStateRef DirectionalLightFactory::SetLightMask(DirectionalLightHandle h, std::uint32_t mask)
    {  return Configure(h,[mask](Light& light) { auto& v = dynamic_cast<DirectionalLight&>(light); v.SetLightMask(mask); }); }
    AssetStateRef DirectionalLightFactory::SetVisibilityFlags(DirectionalLightHandle h, std::uint32_t flags)
    {  return Configure(h,[flags](Light& light) { auto& v = dynamic_cast<DirectionalLight&>(light); v.SetVisibilityFlags(flags); }); }
    AssetStateRef DirectionalLightFactory::SetShadowSettings(DirectionalLightHandle h, const LightShadowSettings& settings)
    { Shadow(settings); return Configure(h,[settings](Light& light) { Shadow(settings); auto& v = dynamic_cast<DirectionalLight&>(light); v.SetShadowSettings(settings); }); }
    AssetStateRef DirectionalLightFactory::SetDirection(DirectionalLightHandle h, float x, float y, float z)
    { Direction(x,y,z); return Configure(h,[x,y,z](Light& light) { Direction(x,y,z); auto& v = dynamic_cast<DirectionalLight&>(light); v.SetDirection(x,y,z); }); }
}
