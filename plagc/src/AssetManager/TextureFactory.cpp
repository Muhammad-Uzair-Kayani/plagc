#include "pch.h"
#include "TextureFactory.h"
#include "ResourceFactory.h"
namespace plagc
{
    TextureFactory& TextureFactory::Get() { static TextureFactory instance; return instance; }
    void TextureFactory::Initialize(RenderFrame& frame) { if (m_Frame) throw std::logic_error("Factory already initialized"); m_Frame = &frame; }
    void TextureFactory::RequireInitialized() const { if (!m_Frame || ResourceFactory::Get().m_WriteFrame != m_Frame) throw std::logic_error("Factory not initialized or frame not synchronized"); }
    TextureHandle TextureFactory::CreateTexture(const std::string& name, const std::string& group, TextureUsage usage)
    { RequireInitialized(); return TextureHandle(ResourceFactory::Get().CreateTexture(name,group,usage)); }
    TextureHandle TextureFactory::CreateCubemap(const std::string& name, const std::string& group, TextureUsage usage)
    { RequireInitialized(); return TextureHandle(ResourceFactory::Get().CreateTexture(name,group,usage,TextureKind::Cubemap)); }
    TextureHandle TextureFactory::CreateTextureArray(const std::string& name, const std::string& group, TextureUsage usage)
    { RequireInitialized(); return TextureHandle(ResourceFactory::Get().CreateTexture(name,group,usage,TextureKind::Texture2DArray)); }
    TextureHandle TextureFactory::CreateLookupTexture(const std::string& name,const std::string& group)
    { RequireInitialized(); return TextureHandle(ResourceFactory::Get().CreateTexture(name,group,TextureUsage::Linear,TextureKind::Lookup2D)); }
    TextureHandle TextureFactory::CreateRenderTexture(const std::string& name, const RenderTextureSettings& settings)
    { RequireInitialized(); return TextureHandle(ResourceFactory::Get().CreateRenderTexture(name,settings)); }
    void TextureFactory::ReleaseTexture(TextureHandle h) { RequireInitialized(); ResourceFactory::Get().ReleaseTypedResource(h.AsResource(),true); }
    AssetState TextureFactory::GetState(TextureHandle h) const { RequireInitialized(); return ResourceFactory::Get().GetTypedResourceState(h.AsResource(),true); }
}
