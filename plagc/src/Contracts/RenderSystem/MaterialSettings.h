#pragma once
#include <cstdint>
#include <cmath>
#include <stdexcept>
#include <initializer_list>
namespace plagc
{
    enum class TextureFilterMode { Point, Linear, Anisotropic };
    enum class TextureAddressMode { Wrap, Clamp, Mirror };
    enum class MaterialCompare { Never, Always, Less, LessEqual, Equal, NotEqual, GreaterEqual, Greater };
    enum class MaterialCull { None, Clockwise, CounterClockwise };
    enum class MaterialPolygon { Solid, Wireframe, Points };
    enum class MaterialBRDF { Default, CookTorrance, BlinnPhong };
    enum class TextureLayerBlend { Alpha, PremultipliedAlpha, Add, Subtract, Multiply, Multiply2X, Screen, Overlay, Lighten, Darken, GrainExtract, GrainMerge, Difference };
    enum class MaterialBlend { Opaque, Alpha, Additive, Modulate };
    struct SamplerSettings {
        TextureFilterMode Min=TextureFilterMode::Linear, Mag=TextureFilterMode::Linear, Mip=TextureFilterMode::Linear;
        TextureAddressMode U=TextureAddressMode::Wrap, V=TextureAddressMode::Wrap, W=TextureAddressMode::Wrap;
        std::uint32_t Anisotropy=1; float MipBias=0;
    };
    struct MaterialRasterSettings {
        bool DepthTest=true, DepthWrite=true;
        MaterialCompare DepthCompare=MaterialCompare::LessEqual;
        MaterialCull Cull=MaterialCull::Clockwise;
        MaterialPolygon Polygon=MaterialPolygon::Solid;
        float ConstantBias=0, SlopeBias=0;
    };
    enum class AlphaToCoverage { Disabled, MSAAOnly, Always };
    struct AlphaTestSettings { MaterialCompare Compare=MaterialCompare::Always; float Threshold=.5f; bool ShadowCasterOnly=false; AlphaToCoverage Coverage=AlphaToCoverage::Disabled; bool Hashing=false; };
    struct DetailMapSettings { float Weight=1, NormalWeight=1, OffsetU=0, OffsetV=0, ScaleU=1, ScaleV=1; };
    struct MaterialUVTransform { float OffsetU=0, OffsetV=0, ScaleU=1, ScaleV=1; bool Enabled=true; };
    template<class E> inline bool MaterialEnumInRange(E v,E last) { return static_cast<int>(v)>=0 && v<=last; }
    inline void ValidateBRDF(MaterialBRDF b) { if(!MaterialEnumInRange(b,MaterialBRDF::BlinnPhong)) throw std::invalid_argument("Invalid BRDF"); }
    inline void ValidateLayerBlend(std::uint8_t layer, TextureLayerBlend b, bool unlit) { if(layer >= (unlit ? 16 : 4) || (unlit && layer==0) || !MaterialEnumInRange(b,TextureLayerBlend::Difference)) throw std::invalid_argument("Invalid texture layer blend"); }
    inline void ValidateSampler(const SamplerSettings& s) {
        for(auto f:{s.Min,s.Mag,s.Mip}) if(!MaterialEnumInRange(f,TextureFilterMode::Anisotropic)) throw std::invalid_argument("Invalid filter");
        for(auto a:{s.U,s.V,s.W}) if(!MaterialEnumInRange(a,TextureAddressMode::Mirror)) throw std::invalid_argument("Invalid address mode");
        if(s.Mip==TextureFilterMode::Anisotropic || s.Anisotropy<1 || s.Anisotropy>16 || !std::isfinite(s.MipBias)) throw std::invalid_argument("Invalid sampler");
    }
    inline void ValidateRaster(const MaterialRasterSettings& s) {
        if(!MaterialEnumInRange(s.DepthCompare,MaterialCompare::Greater) || !MaterialEnumInRange(s.Cull,MaterialCull::CounterClockwise) || !MaterialEnumInRange(s.Polygon,MaterialPolygon::Points) || !std::isfinite(s.ConstantBias) || !std::isfinite(s.SlopeBias)) throw std::invalid_argument("Invalid raster settings");
    }
    inline void ValidateClearCoat(float weight,float roughness)
    {
        if (!(weight>=0.f && weight<=1.f) || !(roughness>=0.001f && roughness<=1.f))
            throw std::invalid_argument("Invalid PBS clear coat settings");
    }
    inline void ValidateAlphaTest(const AlphaTestSettings& s) { if(!MaterialEnumInRange(s.Compare,MaterialCompare::Greater) || !(s.Threshold>=0 && s.Threshold<=1) || !MaterialEnumInRange(s.Coverage,AlphaToCoverage::Always)) throw std::invalid_argument("Invalid alpha test"); }
    inline void ValidateBlend(MaterialBlend b) { if(!MaterialEnumInRange(b,MaterialBlend::Modulate)) throw std::invalid_argument("Invalid blend"); }
    inline void ValidateDetail(std::uint8_t layer,const DetailMapSettings& s) {
        if(layer>=4 || !(s.Weight>=0 && s.Weight<=1) || !std::isfinite(s.NormalWeight) || s.NormalWeight<0) throw std::invalid_argument("Invalid detail layer");
        for(float v:{s.OffsetU,s.OffsetV,s.ScaleU,s.ScaleV}) if(!std::isfinite(v)) throw std::invalid_argument("Invalid detail transform");
    }
    inline void ValidateUVTransform(std::uint8_t layer,const MaterialUVTransform& s) {
        if(layer>=16) throw std::invalid_argument("Invalid layer");
        for(float v:{s.OffsetU,s.OffsetV,s.ScaleU,s.ScaleV}) if(!std::isfinite(v)) throw std::invalid_argument("Invalid UV transform");
    }
}
