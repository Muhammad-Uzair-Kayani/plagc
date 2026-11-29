#pragma once
#include "ResourceHandle.h"
#include "AssetState.h"
namespace plagc
{
    class RenderFrame;
    class TextureFactory final
    {
    public:
        static TextureFactory& Get();
        TextureFactory(const TextureFactory&) = delete;
        TextureFactory& operator=(const TextureFactory&) = delete;
        void Initialize(RenderFrame& frame);
        void Shutdown() noexcept { m_Frame = nullptr; }
        void SetWriteFrame(RenderFrame& frame) { m_Frame = &frame; }
        TextureHandle CreateTexture(const std::string& name, const std::string& group = "General", TextureUsage usage = TextureUsage::ColorSRGB);
        TextureHandle CreateCubemap(const std::string& name, const std::string& group = "General", TextureUsage usage = TextureUsage::Linear);
        TextureHandle CreateTextureArray(const std::string& name, const std::string& group = "General", TextureUsage usage = TextureUsage::ColorSRGB);
        TextureHandle CreateLookupTexture(const std::string& name, const std::string& group = "General");
        TextureHandle CreateRenderTexture(const std::string& name, const RenderTextureSettings& settings = {});
        void ReleaseTexture(TextureHandle handle);
        AssetState GetState(TextureHandle handle) const;
    private:
        TextureFactory() = default;
        void RequireInitialized() const;
        RenderFrame* m_Frame = nullptr;
    };
}
