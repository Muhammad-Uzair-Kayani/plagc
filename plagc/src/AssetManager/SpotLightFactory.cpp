#include "pch.h"
#include "SpotLightFactory.h"
#include "SceneFactory.h"
#include "RenderingValidation.h"
namespace plagc
{
    using namespace RenderingValidation;
    SpotLightFactory& SpotLightFactory::Get() { static SpotLightFactory instance; return instance; }
    void SpotLightFactory::Initialize(RenderFrame& frame) { if (m_Frame) throw std::logic_error("Factory already initialized"); m_Frame = &frame; }
    void SpotLightFactory::RequireInitialized() const { if (!m_Frame || SceneFactory::Get().m_WriteFrame != m_Frame) throw std::logic_error("Factory not initialized or frame not synchronized"); }
    SpotLightHandle SpotLightFactory::CreateLight(SceneHandle scene, const std::string& name, const LightColor& color, float power, float range)
    { RequireInitialized(); return SpotLightHandle(scene,SceneFactory::Get().CreateLightRequest(scene,name,LightType::Spot,color,power,range)); }
    void SpotLightFactory::DestroyLight(SpotLightHandle h)
    { RequireInitialized(); SceneFactory::Get().DestroyTypedLight(h.GetScene(),h.AsSceneLight(),LightType::Spot); }
    AssetState SpotLightFactory::GetState(SpotLightHandle h) const
    { RequireInitialized(); return SceneFactory::Get().GetTypedLightState(h.GetScene(),h.AsSceneLight(),LightType::Spot); }
    AssetStateRef SpotLightFactory::Configure(SpotLightHandle h, std::function<void(Light&)> fn)
    { RequireInitialized(); return SceneFactory::Get().ConfigureLight(h.GetScene(),h.AsSceneLight(),LightType::Spot,std::move(fn)); }
    AssetStateRef SpotLightFactory::SetDiffuseColor(SpotLightHandle h, const LightColor& color)
    { NonNegative({color.R,color.G,color.B}); return Configure(h,[color](Light& light) { NonNegative({color.R,color.G,color.B}); auto& v = dynamic_cast<SpotLight&>(light); v.SetDiffuseColor(color); }); }
    AssetStateRef SpotLightFactory::SetSpecularColor(SpotLightHandle h, const LightColor& color)
    { NonNegative({color.R,color.G,color.B}); return Configure(h,[color](Light& light) { NonNegative({color.R,color.G,color.B}); auto& v = dynamic_cast<SpotLight&>(light); v.SetSpecularColor(color); }); }
    AssetStateRef SpotLightFactory::SetPowerScale(SpotLightHandle h, float power)
    { NonNegative({power}); return Configure(h,[power](Light& light) { NonNegative({power}); auto& v = dynamic_cast<SpotLight&>(light); v.SetPowerScale(power); }); }
    AssetStateRef SpotLightFactory::SetVisible(SpotLightHandle h, bool enabled)
    {  return Configure(h,[enabled](Light& light) { auto& v = dynamic_cast<SpotLight&>(light); v.SetVisible(enabled); }); }
    AssetStateRef SpotLightFactory::SetCastShadows(SpotLightHandle h, bool enabled)
    {  return Configure(h,[enabled](Light& light) { auto& v = dynamic_cast<SpotLight&>(light); v.SetCastShadows(enabled); }); }
    AssetStateRef SpotLightFactory::SetLightMask(SpotLightHandle h, std::uint32_t mask)
    {  return Configure(h,[mask](Light& light) { auto& v = dynamic_cast<SpotLight&>(light); v.SetLightMask(mask); }); }
    AssetStateRef SpotLightFactory::SetVisibilityFlags(SpotLightHandle h, std::uint32_t flags)
    {  return Configure(h,[flags](Light& light) { auto& v = dynamic_cast<SpotLight&>(light); v.SetVisibilityFlags(flags); }); }
    AssetStateRef SpotLightFactory::SetShadowSettings(SpotLightHandle h, const LightShadowSettings& settings)
    { Shadow(settings); return Configure(h,[settings](Light& light) { Shadow(settings); auto& v = dynamic_cast<SpotLight&>(light); v.SetShadowSettings(settings); }); }
    AssetStateRef SpotLightFactory::SetPosition(SpotLightHandle h, float x, float y, float z)
    { Finite({x,y,z}); return Configure(h,[x,y,z](Light& light) { Finite({x,y,z}); auto& v = dynamic_cast<SpotLight&>(light); v.SetPosition(x,y,z); }); }
    AssetStateRef SpotLightFactory::SetAttenuation(SpotLightHandle h, float range, float constant, float linear, float quadratic)
    { Positive({range}); NonNegative({constant,linear,quadratic}); if (!(constant>0 || linear>0 || quadratic>0)) throw std::invalid_argument("Invalid attenuation"); return Configure(h,[range,constant,linear,quadratic](Light& light) { Positive({range}); NonNegative({constant,linear,quadratic}); if (!(constant>0 || linear>0 || quadratic>0)) throw std::invalid_argument("Invalid attenuation"); auto& v = dynamic_cast<SpotLight&>(light); v.SetAttenuation(range,constant,linear,quadratic); }); }
    AssetStateRef SpotLightFactory::SetAttenuationByRadius(SpotLightHandle h, float radius, float threshold)
    { Positive({radius,threshold}); if (threshold>=1) throw std::invalid_argument("Invalid threshold"); return Configure(h,[radius,threshold](Light& light) { Positive({radius,threshold}); if (threshold>=1) throw std::invalid_argument("Invalid threshold"); auto& v = dynamic_cast<SpotLight&>(light); v.SetAttenuationByRadius(radius,threshold); }); }
    AssetStateRef SpotLightFactory::SetDirection(SpotLightHandle h, float x, float y, float z)
    { Direction(x,y,z); return Configure(h,[x,y,z](Light& light) { Direction(x,y,z); auto& v = dynamic_cast<SpotLight&>(light); v.SetDirection(x,y,z); }); }
    AssetStateRef SpotLightFactory::SetSpotlightRange(SpotLightHandle h, float inner, float outer, float falloff)
    { NonNegative({inner,outer}); Positive({falloff}); if (!(outer>0 && outer<180 && outer>=inner)) throw std::invalid_argument("Invalid cone"); return Configure(h,[inner,outer,falloff](Light& light) { NonNegative({inner,outer}); Positive({falloff}); if (!(outer>0 && outer<180 && outer>=inner)) throw std::invalid_argument("Invalid cone"); auto& v = dynamic_cast<SpotLight&>(light); v.SetSpotlightRange(inner,outer,falloff); }); }
}
