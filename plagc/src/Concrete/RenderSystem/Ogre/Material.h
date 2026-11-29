#pragma once
#include "Contracts/RenderSystem/Material.h"
namespace Ogre { class HlmsDatablock; class HlmsPbsDatablock; class HlmsUnlitDatablock; }
namespace plagc
{
    // Native accessor mixin, not a second owner or a public material type.
    class OgreMaterial
    {
    public:
        virtual ~OgreMaterial() = default;
        Ogre::HlmsDatablock* GetOgreDatablock() const { return m_Datablock; }
    protected:
        explicit OgreMaterial(Ogre::HlmsDatablock* native) : m_Datablock(native) {}
        Ogre::HlmsDatablock* m_Datablock;
    };
    class OgrePBSMaterial final : public PBSMaterial, public OgreMaterial
    {
    public:
        explicit OgrePBSMaterial(Ogre::HlmsDatablock* native);
        MaterialType GetType() const override { return MaterialType::PBS; }
        void SetRasterSettings(const MaterialRasterSettings& s) override;
        void SetBlend(MaterialBlend b) override;
        void SetAlphaTest(const AlphaTestSettings& s) override;
        void SetFresnel(const MaterialColor& c, bool separate) override;
        void SetTwoSidedLighting(bool enabled) override;
        void SetEmissiveAsLightmap(bool enabled) override;
        void SetDetailMapSettings(std::uint8_t layer, const DetailMapSettings& s) override;
        void RemoveTexture(MaterialTexture slot) override;
        void SetTextureUVSource(MaterialTexture slot, std::uint8_t uv) override;
        void SetSampler(MaterialTexture slot, const SamplerSettings& s) override;

        void SetColor(const MaterialColor&) override;
        void SetRoughness(float) override;
        void SetMetalness(float) override;
        void SetReceiveShadows(bool) override;
        void SetTexture(MaterialTexture, const std::string&) override;
        void SetTexture(MaterialTexture, Texture&) override;
        void SetBRDF(MaterialBRDF) override;
        void SetDetailBlend(std::uint8_t,TextureLayerBlend) override;
        void SetWorkflow(MaterialWorkflow) override;
        void SetSpecularColor(const MaterialColor&) override;
        void SetEmissiveColor(const MaterialColor&) override;
        void SetNormalMapStrength(float) override;
        void SetTransparency(float, MaterialTransparency) override;
        void SetClearCoat(float weight,float roughness) override;
        void SetRefraction(float opacity,float strength) override;
    private:
        Ogre::HlmsPbsDatablock& Native() const;
    };
    class OgreUnlitMaterial final : public UnlitMaterial, public OgreMaterial
    {
    public:
        explicit OgreUnlitMaterial(Ogre::HlmsDatablock* native);
        MaterialType GetType() const override { return MaterialType::Unlit; }
        void SetRasterSettings(const MaterialRasterSettings& s) override;
        void SetBlend(MaterialBlend b) override;
        void SetAlphaTest(const AlphaTestSettings& s) override;
        void RemoveTextureLayer(std::uint8_t layer) override;
        void SetLayerUVSource(std::uint8_t layer, std::uint8_t uv) override;
        void SetLayerUVTransform(std::uint8_t layer, const MaterialUVTransform& s) override;
        void SetLayerSampler(std::uint8_t layer, const SamplerSettings& s) override;

        void SetColor(const MaterialColor&) override;
        void SetTexture(MaterialTexture, const std::string&) override;
        void SetTexture(MaterialTexture, Texture&) override;
        void SetLayerBlend(std::uint8_t,TextureLayerBlend) override;
        void SetUseColor(bool) override;
        void SetTextureLayer(std::uint8_t, Texture&) override;
    private:
        Ogre::HlmsUnlitDatablock& Native() const;
    };
}
