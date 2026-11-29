#pragma once
#include <cstdint>
#include <string>
#include <stdexcept>
#include "MaterialSettings.h"

namespace plagc
{
	enum class MaterialType
	{
		Unlit,
		PBS
	};

	enum class MaterialTexture
	{
		BaseColor,
		Normal,
		Roughness,
		Metalness,
        Specular,
        Emissive,
        DetailWeight,
        DetailColor0,
        DetailColor1,
        DetailColor2,
        DetailColor3,
        DetailNormal0,
        DetailNormal1,
        DetailNormal2,
        DetailNormal3,
        Reflection
	};

    inline void ValidateMaterialSlot(MaterialTexture s) { if(!MaterialEnumInRange(s,MaterialTexture::Reflection)) throw std::invalid_argument("Invalid material slot"); }
	struct MaterialColor
	{
		float R = 1.0f;
		float G = 1.0f;
		float B = 1.0f;
		float A = 1.0f;
	};

	using MaterialHandle = std::uint64_t;

	constexpr MaterialHandle InvalidMaterial = 0;

    class Texture;
    class Material
    {
    public:
        virtual ~Material() = default;
        virtual void SetRasterSettings(const MaterialRasterSettings& s) = 0;
        virtual void SetBlend(MaterialBlend b) = 0;
        virtual void SetAlphaTest(const AlphaTestSettings& s) = 0;

        virtual MaterialType GetType() const = 0;
        virtual void SetColor(const MaterialColor& color) = 0;
        virtual void SetRoughness(float) { throw std::logic_error("Material does not support roughness"); }
        virtual void SetMetalness(float) { throw std::logic_error("Material does not support metalness"); }
        virtual void SetReceiveShadows(bool) { throw std::logic_error("Material does not support shadow reception"); }
        virtual void SetTexture(MaterialTexture slot, const std::string& filename) = 0;
        virtual void SetTexture(MaterialTexture slot, Texture& texture) = 0;
    };
    enum class MaterialWorkflow { Metallic, Specular, SpecularAsFresnel };
    enum class MaterialTransparency { Opaque, Transparent, Fade };
    class PBSMaterial : public Material
    {
    public:
        virtual void SetRoughness(float) override = 0;
        virtual void SetMetalness(float) override = 0;
        virtual void SetReceiveShadows(bool) override = 0;
        virtual void SetFresnel(const MaterialColor& c, bool separate) = 0;
        virtual void SetTwoSidedLighting(bool enabled) = 0;
        virtual void SetEmissiveAsLightmap(bool enabled) = 0;
        virtual void SetDetailMapSettings(std::uint8_t layer, const DetailMapSettings& s) = 0;
        virtual void RemoveTexture(MaterialTexture slot) = 0;
        virtual void SetTextureUVSource(MaterialTexture slot, std::uint8_t uv) = 0;
        virtual void SetSampler(MaterialTexture slot, const SamplerSettings& s) = 0;
        virtual void SetWorkflow(MaterialWorkflow) = 0;
        virtual void SetBRDF(MaterialBRDF) = 0;
        virtual void SetDetailBlend(std::uint8_t, TextureLayerBlend) = 0;
        virtual void SetSpecularColor(const MaterialColor&) = 0;
        virtual void SetEmissiveColor(const MaterialColor&) = 0;
        virtual void SetNormalMapStrength(float) = 0;
        virtual void SetTransparency(float opacity, MaterialTransparency mode) = 0;
        virtual void SetClearCoat(float,float) { throw std::logic_error("PBS clear coat unavailable"); }
        virtual void SetRefraction(float, float) { throw std::logic_error("PBS refraction unavailable"); }
    };
    class UnlitMaterial : public Material
    {
    public:
        virtual void RemoveTextureLayer(std::uint8_t layer) = 0;
        virtual void SetLayerUVSource(std::uint8_t layer, std::uint8_t uv) = 0;
        virtual void SetLayerUVTransform(std::uint8_t layer, const MaterialUVTransform& s) = 0;
        virtual void SetLayerSampler(std::uint8_t layer, const SamplerSettings& s) = 0;
        virtual void SetUseColor(bool) = 0;
        virtual void SetLayerBlend(std::uint8_t, TextureLayerBlend) = 0;
        virtual void SetTextureLayer(std::uint8_t layer, Texture& texture) = 0;
    };
}
