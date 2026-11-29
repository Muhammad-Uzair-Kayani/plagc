#include "pch.h"
#include "ResourceFactory.h"
#include "PBSMaterialFactory.h"
#include "CommandSystem/TypedMaterialCommands.h"
#include "CommandSystem/CommandAllocator.h"
#include "PingPong/RenderFrame.h"
#include <cmath>
namespace plagc
{
    PBSMaterialFactory& PBSMaterialFactory::Get() { static PBSMaterialFactory instance; return instance; }
    void PBSMaterialFactory::Initialize(RenderFrame& frame) { if (m_Frame) throw std::logic_error("Factory already initialized"); m_Frame = &frame; }
    void PBSMaterialFactory::Shutdown() noexcept { m_Requests.clear(); m_Frame = nullptr; }
    template<typename T, typename... Args> void PBSMaterialFactory::Submit(Args&&... args)
    {
        if (!m_Frame) throw std::logic_error("Factory not initialized");
        auto& allocator = CommandAllocator::Get(); auto* command = allocator.Allocate<T>(std::forward<Args>(args)...);
        try { if (!m_Frame->PushCommand(command)) throw std::runtime_error("Render command queue is full"); }
        catch (...) { allocator.DeAllocate(command); throw; }
    }
    PBSMaterialHandle PBSMaterialFactory::CreateMaterial(const std::string& name)
    {
        if (name.empty()) throw std::invalid_argument("Material name cannot be empty");
        std::lock_guard lock(m_Mutex); PBSMaterialHandle handle{NextMaterialIdentity()};
        auto state = std::make_shared<std::atomic<AssetState>>(AssetState::Requested); m_Requests.emplace(handle.Value,state);
        try { Submit<CreateTypedMaterialCommand<PBSMaterialHandle>>(handle,name,state); }
        catch (...) { m_Requests.erase(handle.Value); throw; }
        return handle;
    }
    void PBSMaterialFactory::DestroyMaterial(PBSMaterialHandle handle)
    {
        std::lock_guard lock(m_Mutex); auto it = m_Requests.find(handle.Value);
        if (it == m_Requests.end() || it->second->load() != AssetState::Ready) throw std::invalid_argument("Material not ready");
        it->second->store(AssetState::ReleaseRequested);
        try { Submit<DestroyTypedMaterialCommand<PBSMaterialHandle>>(handle,it->second); } catch (...) { it->second->store(AssetState::Ready); throw; }
    }
    AssetState PBSMaterialFactory::GetState(PBSMaterialHandle handle) const
    { std::lock_guard lock(m_Mutex); auto it = m_Requests.find(handle.Value); return it == m_Requests.end() ? AssetState::Unloaded : it->second->load(); }
    template<typename F> AssetStateRef PBSMaterialFactory::Configure(PBSMaterialHandle handle, F&& fn)
    {
        std::lock_guard lock(m_Mutex); auto it = m_Requests.find(handle.Value);
        if (it == m_Requests.end()) throw std::invalid_argument("Unknown material handle");
        auto current = it->second->load();
        if (current != AssetState::Requested && current != AssetState::Loading && current != AssetState::Ready) throw std::invalid_argument("Material unavailable");
        auto state = std::make_shared<std::atomic<AssetState>>(AssetState::Requested);
        Submit<ConfigureTypedMaterialCommand<PBSMaterialHandle,std::decay_t<F>>>(handle,std::forward<F>(fn),state); return state;
    }
    AssetStateRef PBSMaterialFactory::SetColor(PBSMaterialHandle handle, const MaterialColor& color)
    { for (float v : {color.R,color.G,color.B,color.A}) if (!std::isfinite(v) || v < 0) throw std::invalid_argument("Invalid material color"); return Configure(handle,[color](PBSMaterial& m) { m.SetColor(color); }); }
    AssetStateRef PBSMaterialFactory::SetRoughness(PBSMaterialHandle handle, float value)
    { if (!(value > 0 && value <= 1)) throw std::invalid_argument("Invalid roughness"); return Configure(handle,[value](PBSMaterial& m) { m.SetRoughness(value); }); }
    AssetStateRef PBSMaterialFactory::SetMetalness(PBSMaterialHandle handle, float value)
    { if (!(value >= 0 && value <= 1)) throw std::invalid_argument("Invalid metalness"); return Configure(handle,[value](PBSMaterial& m) { m.SetMetalness(value); }); }
    AssetStateRef PBSMaterialFactory::SetReceiveShadows(PBSMaterialHandle handle, bool enabled)
    {  return Configure(handle,[enabled](PBSMaterial& m) { m.SetReceiveShadows(enabled); }); }
    AssetStateRef PBSMaterialFactory::SetWorkflow(PBSMaterialHandle handle, MaterialWorkflow mode)
    { if (mode < MaterialWorkflow::Metallic || mode > MaterialWorkflow::SpecularAsFresnel) throw std::invalid_argument("Invalid workflow"); return Configure(handle,[mode](PBSMaterial& m) { m.SetWorkflow(mode); }); }
    AssetStateRef PBSMaterialFactory::SetSpecularColor(PBSMaterialHandle handle, const MaterialColor& color)
    { for (float v : {color.R,color.G,color.B,color.A}) if (!std::isfinite(v) || v < 0) throw std::invalid_argument("Invalid material color"); return Configure(handle,[color](PBSMaterial& m) { m.SetSpecularColor(color); }); }
    AssetStateRef PBSMaterialFactory::SetEmissiveColor(PBSMaterialHandle handle, const MaterialColor& color)
    { for (float v : {color.R,color.G,color.B,color.A}) if (!std::isfinite(v) || v < 0) throw std::invalid_argument("Invalid material color"); return Configure(handle,[color](PBSMaterial& m) { m.SetEmissiveColor(color); }); }
    AssetStateRef PBSMaterialFactory::SetNormalMapStrength(PBSMaterialHandle handle, float value)
    { if (!std::isfinite(value) || value < 0) throw std::invalid_argument("Invalid normal strength"); return Configure(handle,[value](PBSMaterial& m) { m.SetNormalMapStrength(value); }); }
    AssetStateRef PBSMaterialFactory::SetClearCoat(PBSMaterialHandle h,float weight,float roughness)
    {
        ValidateClearCoat(weight,roughness);
        return Configure(h,[=](PBSMaterial& material) { material.SetClearCoat(weight,roughness); });
    }
    AssetStateRef PBSMaterialFactory::SetRefraction(PBSMaterialHandle h,float opacity,float strength)
    {
        if (!(opacity>=0.f && opacity<=1.f) || !std::isfinite(strength))
            throw std::invalid_argument("Invalid PBS refraction settings");
        return Configure(h,[=](PBSMaterial& material) { material.SetRefraction(opacity,strength); });
    }
    AssetStateRef PBSMaterialFactory::SetTransparency(PBSMaterialHandle handle, float opacity, MaterialTransparency mode)
    { if (!(opacity >= 0 && opacity <= 1) || mode < MaterialTransparency::Opaque || mode > MaterialTransparency::Fade) throw std::invalid_argument("Invalid transparency"); return Configure(handle,[opacity,mode](PBSMaterial& m) { m.SetTransparency(opacity,mode); }); }
    AssetStateRef PBSMaterialFactory::SetTexture(PBSMaterialHandle handle, MaterialTexture slot, ResourceHandle texture)
    { ValidateMaterialSlot(slot); if (!texture) throw std::invalid_argument("Invalid texture binding"); return Configure(handle,[slot,texture](PBSMaterial& m) { m.SetTexture(slot,RequireMaterialTexture(texture)); }); }
    AssetStateRef PBSMaterialFactory::SetTexture(PBSMaterialHandle handle, MaterialTexture slot, TextureHandle texture)
    { auto kind=ResourceFactory::Get().RequireTextureKind(texture.AsResource());
      if ((slot==MaterialTexture::Reflection)!=(kind==TextureKind::Cubemap)) throw std::invalid_argument("Texture kind does not match PBS slot");
      return SetTexture(handle,slot,texture.AsResource()); }

    AssetStateRef PBSMaterialFactory::SetRasterSettings(PBSMaterialHandle handle, const MaterialRasterSettings& s)
    { ValidateRaster(s); return Configure(handle,[s](PBSMaterial& m) { m.SetRasterSettings(s); }); }
    AssetStateRef PBSMaterialFactory::SetBlend(PBSMaterialHandle handle, MaterialBlend b)
    { ValidateBlend(b); return Configure(handle,[b](PBSMaterial& m) { m.SetBlend(b); }); }
    AssetStateRef PBSMaterialFactory::SetAlphaTest(PBSMaterialHandle handle, const AlphaTestSettings& s)
    { ValidateAlphaTest(s); return Configure(handle,[s](PBSMaterial& m) { m.SetAlphaTest(s); }); }
    AssetStateRef PBSMaterialFactory::SetFresnel(PBSMaterialHandle handle, const MaterialColor& c, bool separate)
    { for(float v:{c.R,c.G,c.B}) if(!(v>=0 && v<=1)) throw std::invalid_argument("Invalid Fresnel"); return Configure(handle,[c,separate](PBSMaterial& m) { m.SetFresnel(c,separate); }); }
    AssetStateRef PBSMaterialFactory::SetTwoSidedLighting(PBSMaterialHandle handle, bool enabled)
    {  return Configure(handle,[enabled](PBSMaterial& m) { m.SetTwoSidedLighting(enabled); }); }
    AssetStateRef PBSMaterialFactory::SetEmissiveAsLightmap(PBSMaterialHandle handle, bool enabled)
    {  return Configure(handle,[enabled](PBSMaterial& m) { m.SetEmissiveAsLightmap(enabled); }); }
    AssetStateRef PBSMaterialFactory::SetDetailMapSettings(PBSMaterialHandle handle, std::uint8_t layer, const DetailMapSettings& s)
    { ValidateDetail(layer,s); return Configure(handle,[layer,s](PBSMaterial& m) { m.SetDetailMapSettings(layer,s); }); }
    AssetStateRef PBSMaterialFactory::RemoveTexture(PBSMaterialHandle handle, MaterialTexture slot)
    { ValidateMaterialSlot(slot); return Configure(handle,[slot](PBSMaterial& m) { m.RemoveTexture(slot); }); }
    AssetStateRef PBSMaterialFactory::SetTextureUVSource(PBSMaterialHandle handle, MaterialTexture slot, std::uint8_t uv)
    { ValidateMaterialSlot(slot); if(uv>=8 || slot==MaterialTexture::Reflection) throw std::invalid_argument("Invalid UV source"); return Configure(handle,[slot,uv](PBSMaterial& m) { m.SetTextureUVSource(slot,uv); }); }
    AssetStateRef PBSMaterialFactory::SetSampler(PBSMaterialHandle handle, MaterialTexture slot, const SamplerSettings& s)
    { ValidateMaterialSlot(slot); ValidateSampler(s); return Configure(handle,[slot,s](PBSMaterial& m) { m.SetSampler(slot,s); }); }
    PBSMaterialHandle PBSMaterialFactory::CloneMaterial(PBSMaterialHandle source, const std::string& name)
    {
        if (name.empty()) throw std::invalid_argument("Material name cannot be empty");
        std::lock_guard lock(m_Mutex);
        auto it=m_Requests.find(source.Value);
        if (it==m_Requests.end()) throw std::invalid_argument("Unknown source material");
        auto current=it->second->load();
        if (current!=AssetState::Ready && current!=AssetState::Requested && current!=AssetState::Loading) throw std::invalid_argument("Source material unavailable");
        PBSMaterialHandle destination{NextMaterialIdentity()};
        auto state=std::make_shared<std::atomic<AssetState>>(AssetState::Requested);
        m_Requests.emplace(destination.Value,state);
        try { Submit<CloneTypedMaterialCommand<PBSMaterialHandle>>(source,destination,name,state); }
        catch (...) { m_Requests.erase(destination.Value); throw; }
        return destination;
    }
    AssetStateRef PBSMaterialFactory::SetBRDF(PBSMaterialHandle h,MaterialBRDF mode)
    { ValidateBRDF(mode); return Configure(h,[mode](PBSMaterial& m){m.SetBRDF(mode);}); }
    AssetStateRef PBSMaterialFactory::SetDetailBlend(PBSMaterialHandle h,std::uint8_t layer,TextureLayerBlend mode)
    { ValidateLayerBlend(layer,mode,false); return Configure(h,[layer,mode](PBSMaterial& m){m.SetDetailBlend(layer,mode);}); }
    PBSMaterialHandle PBSMaterialFactory::LoadMaterialJSON(const std::string& name,const std::string& file,const std::string& group)
    {
        if (name.empty() || file.empty() || group.empty()) throw std::invalid_argument("Invalid material JSON load request");
        std::lock_guard lock(m_Mutex);
        PBSMaterialHandle handle{NextMaterialIdentity()};
        auto state=std::make_shared<std::atomic<AssetState>>(AssetState::Requested);
        m_Requests.emplace(handle.Value,state);
        try { Submit<LoadTypedMaterialJSONCommand<PBSMaterialHandle>>(handle,name,file,group,state); }
        catch (...) { m_Requests.erase(handle.Value); throw; }
        return handle;
    }
    AssetStateRef PBSMaterialFactory::SaveMaterialJSON(PBSMaterialHandle handle,const std::string& file)
    {
        if (file.empty()) throw std::invalid_argument("Empty material JSON path");
        std::lock_guard lock(m_Mutex);
        const auto it=m_Requests.find(handle.Value);
        if (it==m_Requests.end() || it->second->load()!=AssetState::Ready) throw std::invalid_argument("Material is not ready");
        auto state=std::make_shared<std::atomic<AssetState>>(AssetState::Requested);
        Submit<SaveTypedMaterialJSONCommand<PBSMaterialHandle>>(handle,file,state);
        return state;
    }
}
