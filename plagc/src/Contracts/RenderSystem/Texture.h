#pragma once
#include <string>
#include <cstdint>
#include <stdexcept>

namespace plagc
{
    enum class TextureKind { Texture2D, Cubemap, Texture2DArray, Lookup2D };
    inline void ValidateTextureKind(TextureKind kind) {
        if (kind < TextureKind::Texture2D || kind > TextureKind::Lookup2D) throw std::invalid_argument("Invalid texture kind");
    }
    enum class RenderTextureFormat { RGBA8, RGBA8SRGB, RGBA16Float };
    struct RenderTextureSettings {
        std::uint32_t Width=1024, Height=1024;
        RenderTextureFormat Format=RenderTextureFormat::RGBA8SRGB;
        bool operator==(const RenderTextureSettings&) const = default;
    };
    inline void ValidateRenderTextureSettings(const RenderTextureSettings& s) {
        if (!s.Width || !s.Height || s.Width>16384 || s.Height>16384 ||
            s.Format<RenderTextureFormat::RGBA8 || s.Format>RenderTextureFormat::RGBA16Float)
            throw std::invalid_argument("Invalid render texture settings");
    }
    struct TextureMetadata {
        TextureKind Kind = TextureKind::Texture2D;
        std::uint32_t Width=0, Height=0, Slices=0, MipLevels=0;
        bool RenderTarget=false;
    };
    inline void ValidateColorLUTMetadata(const TextureMetadata& metadata, std::uint32_t size) {
        if (size<2 || size>64 || metadata.Kind!=TextureKind::Lookup2D || metadata.RenderTarget ||
            metadata.Width!=size*size || metadata.Height!=size || metadata.Slices!=1)
            throw std::invalid_argument("Expected linear standalone LUT strip of N*N by N pixels");
    }
    class Texture
    {
    public:
        virtual ~Texture() = default;
        virtual const std::string& GetName() const = 0;
        virtual TextureMetadata GetMetadata() const = 0;
    };
}
