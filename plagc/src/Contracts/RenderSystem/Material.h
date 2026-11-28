#pragma once
#include <cstdint>
#include <string>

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
		Metalness
	};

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
        virtual MaterialType GetType() const = 0;
        virtual void SetColor(const MaterialColor& color) = 0;
        virtual void SetRoughness(float roughness) = 0;
        virtual void SetMetalness(float metalness) = 0;
        virtual void SetReceiveShadows(bool enabled) = 0;
        virtual void SetTexture(MaterialTexture slot, const std::string& filename) = 0;
        virtual void SetTexture(MaterialTexture slot, Texture& texture) = 0;
    };
}
