#pragma once
#include "AssetManager/MaterialHandle.h"
#include "AssetManager/ResourceHandle.h"
#include "AssetManager/AssetState.h"
#include "Contracts/RenderSystem/ResourceManager.h"
#include <mutex>
#include <unordered_map>
namespace plagc
{
    class RenderFrame;
    class PBSMaterialFactory final
    {
    public:
        static PBSMaterialFactory& Get();
        PBSMaterialFactory(const PBSMaterialFactory&) = delete;
        PBSMaterialFactory& operator=(const PBSMaterialFactory&) = delete;
        void Initialize(RenderFrame& frame);
        void Shutdown() noexcept;
        void SetWriteFrame(RenderFrame& frame) { m_Frame = &frame; }
        PBSMaterialHandle CreateMaterial(const std::string& name);
        PBSMaterialHandle LoadMaterialJSON(const std::string& name,const std::string& file,const std::string& group);
        AssetStateRef SaveMaterialJSON(PBSMaterialHandle,const std::string& file);
        PBSMaterialHandle CloneMaterial(PBSMaterialHandle source, const std::string& name);
        void DestroyMaterial(PBSMaterialHandle handle);
        AssetState GetState(PBSMaterialHandle handle) const;
        AssetStateRef SetColor(PBSMaterialHandle handle, const MaterialColor& color);
        AssetStateRef SetRoughness(PBSMaterialHandle handle, float value);
        AssetStateRef SetMetalness(PBSMaterialHandle handle, float value);
        AssetStateRef SetReceiveShadows(PBSMaterialHandle handle, bool enabled);
        AssetStateRef SetBRDF(PBSMaterialHandle handle, MaterialBRDF mode);
        AssetStateRef SetDetailBlend(PBSMaterialHandle handle, std::uint8_t layer, TextureLayerBlend mode);
        AssetStateRef SetWorkflow(PBSMaterialHandle handle, MaterialWorkflow mode);
        AssetStateRef SetSpecularColor(PBSMaterialHandle handle, const MaterialColor& color);
        AssetStateRef SetEmissiveColor(PBSMaterialHandle handle, const MaterialColor& color);
        AssetStateRef SetNormalMapStrength(PBSMaterialHandle handle, float value);
        AssetStateRef SetClearCoat(PBSMaterialHandle,float weight,float roughness);
        AssetStateRef SetRefraction(PBSMaterialHandle,float opacity,float strength);
        AssetStateRef SetTransparency(PBSMaterialHandle handle, float opacity, MaterialTransparency mode);
        AssetStateRef SetTexture(PBSMaterialHandle handle, MaterialTexture slot, ResourceHandle texture);
        AssetStateRef SetTexture(PBSMaterialHandle handle, MaterialTexture slot, TextureHandle texture);
        AssetStateRef SetRasterSettings(PBSMaterialHandle handle, const MaterialRasterSettings& s);
        AssetStateRef SetBlend(PBSMaterialHandle handle, MaterialBlend b);
        AssetStateRef SetAlphaTest(PBSMaterialHandle handle, const AlphaTestSettings& s);
        AssetStateRef SetFresnel(PBSMaterialHandle handle, const MaterialColor& c, bool separate);
        AssetStateRef SetTwoSidedLighting(PBSMaterialHandle handle, bool enabled);
        AssetStateRef SetEmissiveAsLightmap(PBSMaterialHandle handle, bool enabled);
        AssetStateRef SetDetailMapSettings(PBSMaterialHandle handle, std::uint8_t layer, const DetailMapSettings& s);
        AssetStateRef RemoveTexture(PBSMaterialHandle handle, MaterialTexture slot);
        AssetStateRef SetTextureUVSource(PBSMaterialHandle handle, MaterialTexture slot, std::uint8_t uv);
        AssetStateRef SetSampler(PBSMaterialHandle handle, MaterialTexture slot, const SamplerSettings& s);
    private:
        PBSMaterialFactory() = default;
        template<typename T,typename... Args> void Submit(Args&&... args);
        template<typename F> AssetStateRef Configure(PBSMaterialHandle handle, F&& fn);
        RenderFrame* m_Frame = nullptr;
        mutable std::mutex m_Mutex;
        std::unordered_map<MaterialHandle,AssetStateRef> m_Requests;
    };
}
