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
    class UnlitMaterialFactory final
    {
    public:
        static UnlitMaterialFactory& Get();
        UnlitMaterialFactory(const UnlitMaterialFactory&) = delete;
        UnlitMaterialFactory& operator=(const UnlitMaterialFactory&) = delete;
        void Initialize(RenderFrame& frame);
        void Shutdown() noexcept;
        void SetWriteFrame(RenderFrame& frame) { m_Frame = &frame; }
        UnlitMaterialHandle CreateMaterial(const std::string& name);
        UnlitMaterialHandle LoadMaterialJSON(const std::string& name,const std::string& file,const std::string& group);
        AssetStateRef SaveMaterialJSON(UnlitMaterialHandle,const std::string& file);
        UnlitMaterialHandle CloneMaterial(UnlitMaterialHandle source, const std::string& name);
        void DestroyMaterial(UnlitMaterialHandle handle);
        AssetState GetState(UnlitMaterialHandle handle) const;
        AssetStateRef SetColor(UnlitMaterialHandle handle, const MaterialColor& color);
        AssetStateRef SetLayerBlend(UnlitMaterialHandle handle, std::uint8_t layer, TextureLayerBlend mode);
        AssetStateRef SetUseColor(UnlitMaterialHandle handle, bool enabled);
        AssetStateRef SetTextureLayer(UnlitMaterialHandle handle, std::uint8_t layer, ResourceHandle texture);
        AssetStateRef SetTextureLayer(UnlitMaterialHandle handle, std::uint8_t layer, TextureHandle texture);
        AssetStateRef SetRasterSettings(UnlitMaterialHandle handle, const MaterialRasterSettings& s);
        AssetStateRef SetBlend(UnlitMaterialHandle handle, MaterialBlend b);
        AssetStateRef SetAlphaTest(UnlitMaterialHandle handle, const AlphaTestSettings& s);
        AssetStateRef RemoveTextureLayer(UnlitMaterialHandle handle, std::uint8_t layer);
        AssetStateRef SetLayerUVSource(UnlitMaterialHandle handle, std::uint8_t layer, std::uint8_t uv);
        AssetStateRef SetLayerUVTransform(UnlitMaterialHandle handle, std::uint8_t layer, const MaterialUVTransform& s);
        AssetStateRef SetLayerSampler(UnlitMaterialHandle handle, std::uint8_t layer, const SamplerSettings& s);
    private:
        UnlitMaterialFactory() = default;
        template<typename T,typename... Args> void Submit(Args&&... args);
        template<typename F> AssetStateRef Configure(UnlitMaterialHandle handle, F&& fn);
        RenderFrame* m_Frame = nullptr;
        mutable std::mutex m_Mutex;
        std::unordered_map<MaterialHandle,AssetStateRef> m_Requests;
    };
}
