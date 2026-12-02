#include "pch.h"
#include "AreaLightFactory.h"
#include "SceneFactory.h"
#include "RenderingValidation.h"
#include "ResourceFactory.h"
#include "Contracts/RenderSystem/ResourceManager.h"
namespace plagc
{
    using namespace RenderingValidation;
    AreaLightFactory& AreaLightFactory::Get() { static AreaLightFactory instance; return instance; }
    void AreaLightFactory::Initialize(RenderFrame& frame) { if (m_Frame) throw std::logic_error("Factory already initialized"); m_Frame = &frame; }
    void AreaLightFactory::RequireInitialized() const { if (!m_Frame || SceneFactory::Get().m_WriteFrame != m_Frame) throw std::logic_error("Factory not initialized or frame not synchronized"); }
    AreaLightHandle AreaLightFactory::CreateLight(SceneHandle scene, const std::string& name, const LightColor& color, float power, float range)
    { RequireInitialized(); return AreaLightHandle(scene,SceneFactory::Get().CreateLightRequest(scene,name,LightType::Area,color,power,range)); }
    void AreaLightFactory::DestroyLight(AreaLightHandle h)
    { RequireInitialized(); SceneFactory::Get().DestroyTypedLight(h.GetScene(),h.AsSceneLight(),LightType::Area); }
    AssetState AreaLightFactory::GetState(AreaLightHandle h) const
    { RequireInitialized(); return SceneFactory::Get().GetTypedLightState(h.GetScene(),h.AsSceneLight(),LightType::Area); }
    AssetStateRef AreaLightFactory::Configure(AreaLightHandle h, std::function<void(Light&)> fn)
    { RequireInitialized(); return SceneFactory::Get().ConfigureLight(h.GetScene(),h.AsSceneLight(),LightType::Area,std::move(fn)); }
    AssetStateRef AreaLightFactory::SetDiffuseColor(AreaLightHandle h, const LightColor& color)
    { NonNegative({color.R,color.G,color.B}); return Configure(h,[color](Light& light) { NonNegative({color.R,color.G,color.B}); auto& v = dynamic_cast<AreaLight&>(light); v.SetDiffuseColor(color); }); }
    AssetStateRef AreaLightFactory::SetSpecularColor(AreaLightHandle h, const LightColor& color)
    { NonNegative({color.R,color.G,color.B}); return Configure(h,[color](Light& light) { NonNegative({color.R,color.G,color.B}); auto& v = dynamic_cast<AreaLight&>(light); v.SetSpecularColor(color); }); }
    AssetStateRef AreaLightFactory::SetPowerScale(AreaLightHandle h, float power)
    { NonNegative({power}); return Configure(h,[power](Light& light) { NonNegative({power}); auto& v = dynamic_cast<AreaLight&>(light); v.SetPowerScale(power); }); }
    AssetStateRef AreaLightFactory::SetVisible(AreaLightHandle h, bool enabled)
    {  return Configure(h,[enabled](Light& light) { auto& v = dynamic_cast<AreaLight&>(light); v.SetVisible(enabled); }); }
    AssetStateRef AreaLightFactory::SetCastShadows(AreaLightHandle h, bool enabled)
    { if (enabled) throw std::invalid_argument("Area shadow maps unsupported"); return Configure(h,[enabled](Light& light) { if (enabled) throw std::invalid_argument("Area shadow maps unsupported"); auto& v = dynamic_cast<AreaLight&>(light); v.SetCastShadows(enabled); }); }
    AssetStateRef AreaLightFactory::SetLightMask(AreaLightHandle h, std::uint32_t mask)
    {  return Configure(h,[mask](Light& light) { auto& v = dynamic_cast<AreaLight&>(light); v.SetLightMask(mask); }); }
    AssetStateRef AreaLightFactory::SetVisibilityFlags(AreaLightHandle h, std::uint32_t flags)
    {  return Configure(h,[flags](Light& light) { auto& v = dynamic_cast<AreaLight&>(light); v.SetVisibilityFlags(flags); }); }
    AssetStateRef AreaLightFactory::SetShadowSettings(AreaLightHandle h, const LightShadowSettings& settings)
    { Shadow(settings); return Configure(h,[settings](Light& light) { Shadow(settings); auto& v = dynamic_cast<AreaLight&>(light); v.SetShadowSettings(settings); }); }
    AssetStateRef AreaLightFactory::SetPosition(AreaLightHandle h, float x, float y, float z)
    { Finite({x,y,z}); return Configure(h,[x,y,z](Light& light) { Finite({x,y,z}); auto& v = dynamic_cast<AreaLight&>(light); v.SetPosition(x,y,z); }); }
    AssetStateRef AreaLightFactory::SetAttenuation(AreaLightHandle h, float range, float constant, float linear, float quadratic)
    { Positive({range}); NonNegative({constant,linear,quadratic}); if (!(constant>0 || linear>0 || quadratic>0)) throw std::invalid_argument("Invalid attenuation"); return Configure(h,[range,constant,linear,quadratic](Light& light) { Positive({range}); NonNegative({constant,linear,quadratic}); if (!(constant>0 || linear>0 || quadratic>0)) throw std::invalid_argument("Invalid attenuation"); auto& v = dynamic_cast<AreaLight&>(light); v.SetAttenuation(range,constant,linear,quadratic); }); }
    AssetStateRef AreaLightFactory::SetAttenuationByRadius(AreaLightHandle h, float radius, float threshold)
    { Positive({radius,threshold}); if (threshold>=1) throw std::invalid_argument("Invalid threshold"); return Configure(h,[radius,threshold](Light& light) { Positive({radius,threshold}); if (threshold>=1) throw std::invalid_argument("Invalid threshold"); auto& v = dynamic_cast<AreaLight&>(light); v.SetAttenuationByRadius(radius,threshold); }); }
    AssetStateRef AreaLightFactory::SetDirection(AreaLightHandle h, float x, float y, float z)
    { Direction(x,y,z); return Configure(h,[x,y,z](Light& light) { Direction(x,y,z); auto& v = dynamic_cast<AreaLight&>(light); v.SetDirection(x,y,z); }); }
    AssetStateRef AreaLightFactory::SetSize(AreaLightHandle h, float width, float height)
    { Positive({width,height}); return Configure(h,[width,height](Light& light) { Positive({width,height}); auto& v = dynamic_cast<AreaLight&>(light); v.SetSize(width,height); }); }
    AssetStateRef AreaLightFactory::SetDoubleSided(AreaLightHandle h, bool enabled)
    {  return Configure(h,[enabled](Light& light) { auto& v = dynamic_cast<AreaLight&>(light); v.SetDoubleSided(enabled); }); }
    AssetStateRef AreaLightFactory::SetMode(AreaLightHandle h, AreaLightMode mode)
    { ValidateAreaLightMode(mode); return Configure(h,[mode](Light& light) { ValidateAreaLightMode(mode); dynamic_cast<AreaLight&>(light).SetMode(mode); }); }
    AssetStateRef AreaLightFactory::SetTexture(AreaLightHandle h, TextureHandle texture)
    {
        auto state = ResourceFactory::Get().GetResourceState(texture);
        if (!texture || (state != AssetState::Requested && state != AssetState::Loading && state != AssetState::Ready))
            throw std::invalid_argument("Area light mask texture unavailable");
        return Configure(h,[texture](Light& light) {
            auto* native = ResourceManager::Get().GetTexture(texture.AsResource());
            if (!native) throw std::invalid_argument("Stale area light texture handle");
            dynamic_cast<AreaLight&>(light).SetTexture(native);
        });
    }
    AssetStateRef AreaLightFactory::ClearTexture(AreaLightHandle h)
    { return Configure(h,[](Light& light) { dynamic_cast<AreaLight&>(light).SetTexture(nullptr); }); }
}
