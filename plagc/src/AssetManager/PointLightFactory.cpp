#include "pch.h"
#include "PointLightFactory.h"
#include "SceneFactory.h"
#include "RenderingValidation.h"
namespace plagc
{
    using namespace RenderingValidation;
    PointLightFactory& PointLightFactory::Get() { static PointLightFactory instance; return instance; }
    void PointLightFactory::Initialize(RenderFrame& frame) { if (m_Frame) throw std::logic_error("Factory already initialized"); m_Frame = &frame; }
    void PointLightFactory::RequireInitialized() const { if (!m_Frame || SceneFactory::Get().m_WriteFrame != m_Frame) throw std::logic_error("Factory not initialized or frame not synchronized"); }
    PointLightHandle PointLightFactory::CreateLight(SceneHandle scene, const std::string& name, const LightColor& color, float power, float range)
    { RequireInitialized(); return PointLightHandle(scene,SceneFactory::Get().CreateLightRequest(scene,name,LightType::Point,color,power,range)); }
    void PointLightFactory::DestroyLight(PointLightHandle h)
    { RequireInitialized(); SceneFactory::Get().DestroyTypedLight(h.GetScene(),h.AsSceneLight(),LightType::Point); }
    AssetState PointLightFactory::GetState(PointLightHandle h) const
    { RequireInitialized(); return SceneFactory::Get().GetTypedLightState(h.GetScene(),h.AsSceneLight(),LightType::Point); }
    AssetStateRef PointLightFactory::Configure(PointLightHandle h, std::function<void(Light&)> fn)
    { RequireInitialized(); return SceneFactory::Get().ConfigureLight(h.GetScene(),h.AsSceneLight(),LightType::Point,std::move(fn)); }
    AssetStateRef PointLightFactory::SetDiffuseColor(PointLightHandle h, const LightColor& color)
    { NonNegative({color.R,color.G,color.B}); return Configure(h,[color](Light& light) { NonNegative({color.R,color.G,color.B}); auto& v = dynamic_cast<PointLight&>(light); v.SetDiffuseColor(color); }); }
    AssetStateRef PointLightFactory::SetSpecularColor(PointLightHandle h, const LightColor& color)
    { NonNegative({color.R,color.G,color.B}); return Configure(h,[color](Light& light) { NonNegative({color.R,color.G,color.B}); auto& v = dynamic_cast<PointLight&>(light); v.SetSpecularColor(color); }); }
    AssetStateRef PointLightFactory::SetPowerScale(PointLightHandle h, float power)
    { NonNegative({power}); return Configure(h,[power](Light& light) { NonNegative({power}); auto& v = dynamic_cast<PointLight&>(light); v.SetPowerScale(power); }); }
    AssetStateRef PointLightFactory::SetVisible(PointLightHandle h, bool enabled)
    {  return Configure(h,[enabled](Light& light) { auto& v = dynamic_cast<PointLight&>(light); v.SetVisible(enabled); }); }
    AssetStateRef PointLightFactory::SetCastShadows(PointLightHandle h, bool enabled)
    {  return Configure(h,[enabled](Light& light) { auto& v = dynamic_cast<PointLight&>(light); v.SetCastShadows(enabled); }); }
    AssetStateRef PointLightFactory::SetLightMask(PointLightHandle h, std::uint32_t mask)
    {  return Configure(h,[mask](Light& light) { auto& v = dynamic_cast<PointLight&>(light); v.SetLightMask(mask); }); }
    AssetStateRef PointLightFactory::SetVisibilityFlags(PointLightHandle h, std::uint32_t flags)
    {  return Configure(h,[flags](Light& light) { auto& v = dynamic_cast<PointLight&>(light); v.SetVisibilityFlags(flags); }); }
    AssetStateRef PointLightFactory::SetShadowSettings(PointLightHandle h, const LightShadowSettings& settings)
    { Shadow(settings); return Configure(h,[settings](Light& light) { Shadow(settings); auto& v = dynamic_cast<PointLight&>(light); v.SetShadowSettings(settings); }); }
    AssetStateRef PointLightFactory::SetPosition(PointLightHandle h, float x, float y, float z)
    { Finite({x,y,z}); return Configure(h,[x,y,z](Light& light) { Finite({x,y,z}); auto& v = dynamic_cast<PointLight&>(light); v.SetPosition(x,y,z); }); }
    AssetStateRef PointLightFactory::SetAttenuation(PointLightHandle h, float range, float constant, float linear, float quadratic)
    { Positive({range}); NonNegative({constant,linear,quadratic}); if (!(constant>0 || linear>0 || quadratic>0)) throw std::invalid_argument("Invalid attenuation"); return Configure(h,[range,constant,linear,quadratic](Light& light) { Positive({range}); NonNegative({constant,linear,quadratic}); if (!(constant>0 || linear>0 || quadratic>0)) throw std::invalid_argument("Invalid attenuation"); auto& v = dynamic_cast<PointLight&>(light); v.SetAttenuation(range,constant,linear,quadratic); }); }
    AssetStateRef PointLightFactory::SetAttenuationByRadius(PointLightHandle h, float radius, float threshold)
    { Positive({radius,threshold}); if (threshold>=1) throw std::invalid_argument("Invalid threshold"); return Configure(h,[radius,threshold](Light& light) { Positive({radius,threshold}); if (threshold>=1) throw std::invalid_argument("Invalid threshold"); auto& v = dynamic_cast<PointLight&>(light); v.SetAttenuationByRadius(radius,threshold); }); }
}
