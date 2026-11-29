#include "pch.h"
#include "ResourceFactory.h"
#include "UnlitMaterialFactory.h"
#include "CommandSystem/TypedMaterialCommands.h"
#include "CommandSystem/CommandAllocator.h"
#include "PingPong/RenderFrame.h"
#include <cmath>
namespace plagc
{
    UnlitMaterialFactory& UnlitMaterialFactory::Get() { static UnlitMaterialFactory instance; return instance; }
    void UnlitMaterialFactory::Initialize(RenderFrame& frame) { if (m_Frame) throw std::logic_error("Factory already initialized"); m_Frame = &frame; }
    void UnlitMaterialFactory::Shutdown() noexcept { m_Requests.clear(); m_Frame = nullptr; }
    template<typename T, typename... Args> void UnlitMaterialFactory::Submit(Args&&... args)
    {
        if (!m_Frame) throw std::logic_error("Factory not initialized");
        auto& allocator = CommandAllocator::Get(); auto* command = allocator.Allocate<T>(std::forward<Args>(args)...);
        try { if (!m_Frame->PushCommand(command)) throw std::runtime_error("Render command queue is full"); }
        catch (...) { allocator.DeAllocate(command); throw; }
    }
    UnlitMaterialHandle UnlitMaterialFactory::CreateMaterial(const std::string& name)
    {
        if (name.empty()) throw std::invalid_argument("Material name cannot be empty");
        std::lock_guard lock(m_Mutex); UnlitMaterialHandle handle{NextMaterialIdentity()};
        auto state = std::make_shared<std::atomic<AssetState>>(AssetState::Requested); m_Requests.emplace(handle.Value,state);
        try { Submit<CreateTypedMaterialCommand<UnlitMaterialHandle>>(handle,name,state); }
        catch (...) { m_Requests.erase(handle.Value); throw; }
        return handle;
    }
    void UnlitMaterialFactory::DestroyMaterial(UnlitMaterialHandle handle)
    {
        std::lock_guard lock(m_Mutex); auto it = m_Requests.find(handle.Value);
        if (it == m_Requests.end() || it->second->load() != AssetState::Ready) throw std::invalid_argument("Material not ready");
        it->second->store(AssetState::ReleaseRequested);
        try { Submit<DestroyTypedMaterialCommand<UnlitMaterialHandle>>(handle,it->second); } catch (...) { it->second->store(AssetState::Ready); throw; }
    }
    AssetState UnlitMaterialFactory::GetState(UnlitMaterialHandle handle) const
    { std::lock_guard lock(m_Mutex); auto it = m_Requests.find(handle.Value); return it == m_Requests.end() ? AssetState::Unloaded : it->second->load(); }
    template<typename F> AssetStateRef UnlitMaterialFactory::Configure(UnlitMaterialHandle handle, F&& fn)
    {
        std::lock_guard lock(m_Mutex); auto it = m_Requests.find(handle.Value);
        if (it == m_Requests.end()) throw std::invalid_argument("Unknown material handle");
        auto current = it->second->load();
        if (current != AssetState::Requested && current != AssetState::Loading && current != AssetState::Ready) throw std::invalid_argument("Material unavailable");
        auto state = std::make_shared<std::atomic<AssetState>>(AssetState::Requested);
        Submit<ConfigureTypedMaterialCommand<UnlitMaterialHandle,std::decay_t<F>>>(handle,std::forward<F>(fn),state); return state;
    }
    AssetStateRef UnlitMaterialFactory::SetColor(UnlitMaterialHandle handle, const MaterialColor& color)
    { for (float v : {color.R,color.G,color.B,color.A}) if (!std::isfinite(v) || v < 0) throw std::invalid_argument("Invalid material color"); return Configure(handle,[color](UnlitMaterial& m) { m.SetColor(color); }); }
    AssetStateRef UnlitMaterialFactory::SetUseColor(UnlitMaterialHandle handle, bool enabled)
    {  return Configure(handle,[enabled](UnlitMaterial& m) { m.SetUseColor(enabled); }); }
    AssetStateRef UnlitMaterialFactory::SetTextureLayer(UnlitMaterialHandle handle, std::uint8_t layer, ResourceHandle texture)
    { if (layer >= 16 || !texture) throw std::invalid_argument("Invalid texture layer"); return Configure(handle,[layer,texture](UnlitMaterial& m) { m.SetTextureLayer(layer,RequireMaterialTexture(texture)); }); }
    AssetStateRef UnlitMaterialFactory::SetTextureLayer(UnlitMaterialHandle handle, std::uint8_t layer, TextureHandle texture)
    { ResourceFactory::Get().RequireTextureRequest(texture.AsResource()); return SetTextureLayer(handle,layer,texture.AsResource()); }

    AssetStateRef UnlitMaterialFactory::SetRasterSettings(UnlitMaterialHandle handle, const MaterialRasterSettings& s)
    { ValidateRaster(s); return Configure(handle,[s](UnlitMaterial& m) { m.SetRasterSettings(s); }); }
    AssetStateRef UnlitMaterialFactory::SetBlend(UnlitMaterialHandle handle, MaterialBlend b)
    { ValidateBlend(b); return Configure(handle,[b](UnlitMaterial& m) { m.SetBlend(b); }); }
    AssetStateRef UnlitMaterialFactory::SetAlphaTest(UnlitMaterialHandle handle, const AlphaTestSettings& s)
    { ValidateAlphaTest(s); return Configure(handle,[s](UnlitMaterial& m) { m.SetAlphaTest(s); }); }
    AssetStateRef UnlitMaterialFactory::RemoveTextureLayer(UnlitMaterialHandle handle, std::uint8_t layer)
    { if(layer>=16) throw std::invalid_argument("Invalid layer"); return Configure(handle,[layer](UnlitMaterial& m) { m.RemoveTextureLayer(layer); }); }
    AssetStateRef UnlitMaterialFactory::SetLayerUVSource(UnlitMaterialHandle handle, std::uint8_t layer, std::uint8_t uv)
    { if(layer>=16 || uv>=8) throw std::invalid_argument("Invalid layer or UV source"); return Configure(handle,[layer,uv](UnlitMaterial& m) { m.SetLayerUVSource(layer,uv); }); }
    AssetStateRef UnlitMaterialFactory::SetLayerUVTransform(UnlitMaterialHandle handle, std::uint8_t layer, const MaterialUVTransform& s)
    { ValidateUVTransform(layer,s); return Configure(handle,[layer,s](UnlitMaterial& m) { m.SetLayerUVTransform(layer,s); }); }
    AssetStateRef UnlitMaterialFactory::SetLayerSampler(UnlitMaterialHandle handle, std::uint8_t layer, const SamplerSettings& s)
    { if(layer>=16) throw std::invalid_argument("Invalid layer"); ValidateSampler(s); return Configure(handle,[layer,s](UnlitMaterial& m) { m.SetLayerSampler(layer,s); }); }
    UnlitMaterialHandle UnlitMaterialFactory::CloneMaterial(UnlitMaterialHandle source, const std::string& name)
    {
        if (name.empty()) throw std::invalid_argument("Material name cannot be empty");
        std::lock_guard lock(m_Mutex);
        auto it=m_Requests.find(source.Value);
        if (it==m_Requests.end()) throw std::invalid_argument("Unknown source material");
        auto current=it->second->load();
        if (current!=AssetState::Ready && current!=AssetState::Requested && current!=AssetState::Loading) throw std::invalid_argument("Source material unavailable");
        UnlitMaterialHandle destination{NextMaterialIdentity()};
        auto state=std::make_shared<std::atomic<AssetState>>(AssetState::Requested);
        m_Requests.emplace(destination.Value,state);
        try { Submit<CloneTypedMaterialCommand<UnlitMaterialHandle>>(source,destination,name,state); }
        catch (...) { m_Requests.erase(destination.Value); throw; }
        return destination;
    }
    AssetStateRef UnlitMaterialFactory::SetLayerBlend(UnlitMaterialHandle h,std::uint8_t layer,TextureLayerBlend mode)
    { ValidateLayerBlend(layer,mode,true); return Configure(h,[layer,mode](UnlitMaterial& m){m.SetLayerBlend(layer,mode);}); }
    UnlitMaterialHandle UnlitMaterialFactory::LoadMaterialJSON(const std::string& name,const std::string& file,const std::string& group)
    {
        if (name.empty() || file.empty() || group.empty()) throw std::invalid_argument("Invalid material JSON load request");
        std::lock_guard lock(m_Mutex);
        UnlitMaterialHandle handle{NextMaterialIdentity()};
        auto state=std::make_shared<std::atomic<AssetState>>(AssetState::Requested);
        m_Requests.emplace(handle.Value,state);
        try { Submit<LoadTypedMaterialJSONCommand<UnlitMaterialHandle>>(handle,name,file,group,state); }
        catch (...) { m_Requests.erase(handle.Value); throw; }
        return handle;
    }
    AssetStateRef UnlitMaterialFactory::SaveMaterialJSON(UnlitMaterialHandle handle,const std::string& file)
    {
        if (file.empty()) throw std::invalid_argument("Empty material JSON path");
        std::lock_guard lock(m_Mutex);
        const auto it=m_Requests.find(handle.Value);
        if (it==m_Requests.end() || it->second->load()!=AssetState::Ready) throw std::invalid_argument("Material is not ready");
        auto state=std::make_shared<std::atomic<AssetState>>(AssetState::Requested);
        Submit<SaveTypedMaterialJSONCommand<UnlitMaterialHandle>>(handle,file,state);
        return state;
    }
}
