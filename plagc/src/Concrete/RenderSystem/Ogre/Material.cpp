#include "pch.h"
#include "Material.h"
#include "Texture.h"
#include <OgreHlmsPbsDatablock.h>
#include <OgreHlmsSamplerblock.h>
#include <OgreHlmsUnlitDatablock.h>
#include <OgreColourValue.h>
#include <OgreVector3.h>
#include <OgreVector4.h>
#include <OgreMatrix4.h>
#include <OgreHlmsDatablock.h>
#include <stdexcept>
#include <cmath>
namespace plagc
{
    namespace
    {
        Ogre::PbsTextureTypes Slot(MaterialTexture slot)
        {
            switch (slot)
            {
            case MaterialTexture::BaseColor: return Ogre::PBSM_DIFFUSE;
            case MaterialTexture::Normal: return Ogre::PBSM_NORMAL;
            case MaterialTexture::Roughness: return Ogre::PBSM_ROUGHNESS;
            case MaterialTexture::Metalness: return Ogre::PBSM_METALLIC;
            case MaterialTexture::Specular: return Ogre::PBSM_SPECULAR;
            case MaterialTexture::Emissive: return Ogre::PBSM_EMISSIVE;
            case MaterialTexture::Reflection: return Ogre::PBSM_REFLECTION;
            case MaterialTexture::DetailWeight: return Ogre::PBSM_DETAIL_WEIGHT;
            case MaterialTexture::DetailColor0: return Ogre::PBSM_DETAIL0;
            case MaterialTexture::DetailColor1: return Ogre::PBSM_DETAIL1;
            case MaterialTexture::DetailColor2: return Ogre::PBSM_DETAIL2;
            case MaterialTexture::DetailColor3: return Ogre::PBSM_DETAIL3;
            case MaterialTexture::DetailNormal0: return Ogre::PBSM_DETAIL0_NM;
            case MaterialTexture::DetailNormal1: return Ogre::PBSM_DETAIL1_NM;
            case MaterialTexture::DetailNormal2: return Ogre::PBSM_DETAIL2_NM;
            case MaterialTexture::DetailNormal3: return Ogre::PBSM_DETAIL3_NM;
            default: throw std::invalid_argument("Unsupported PBS texture slot");
            }
        }
        Ogre::CompareFunction Compare(MaterialCompare c)
        {
            switch(c) {
            case MaterialCompare::Never: return Ogre::CMPF_ALWAYS_FAIL;
            case MaterialCompare::Always: return Ogre::CMPF_ALWAYS_PASS;
            case MaterialCompare::Less: return Ogre::CMPF_LESS;
            case MaterialCompare::LessEqual: return Ogre::CMPF_LESS_EQUAL;
            case MaterialCompare::Equal: return Ogre::CMPF_EQUAL;
            case MaterialCompare::NotEqual: return Ogre::CMPF_NOT_EQUAL;
            case MaterialCompare::GreaterEqual: return Ogre::CMPF_GREATER_EQUAL;
            case MaterialCompare::Greater: return Ogre::CMPF_GREATER;
            }
            throw std::invalid_argument("Invalid comparison");
        }
        auto Filter(TextureFilterMode f)
        { return f==TextureFilterMode::Point?Ogre::FO_POINT:f==TextureFilterMode::Linear?Ogre::FO_LINEAR:Ogre::FO_ANISOTROPIC; }
        auto Address(TextureAddressMode a)
        { return a==TextureAddressMode::Wrap?Ogre::TAM_WRAP:a==TextureAddressMode::Clamp?Ogre::TAM_CLAMP:Ogre::TAM_MIRROR; }
        Ogre::HlmsSamplerblock Sampler(const SamplerSettings& s)
        {
            ValidateSampler(s); Ogre::HlmsSamplerblock block;
            block.mMinFilter=Filter(s.Min); block.mMagFilter=Filter(s.Mag); block.mMipFilter=Filter(s.Mip);
            block.mU=Address(s.U); block.mV=Address(s.V); block.mW=Address(s.W);
            block.mMaxAnisotropy=static_cast<float>(s.Anisotropy); block.mMipLodBias=s.MipBias;
            return block;
        }
        void ApplyRaster(Ogre::HlmsDatablock& d,const MaterialRasterSettings& s)
        {
            ValidateRaster(s); Ogre::HlmsMacroblock block=*d.getMacroblock();
            block.mDepthCheck=s.DepthTest; block.mDepthWrite=s.DepthWrite; block.mDepthFunc=Compare(s.DepthCompare);
            block.mCullMode=s.Cull==MaterialCull::None?Ogre::CULL_NONE:s.Cull==MaterialCull::Clockwise?Ogre::CULL_CLOCKWISE:Ogre::CULL_ANTICLOCKWISE;
            block.mPolygonMode=s.Polygon==MaterialPolygon::Solid?Ogre::PM_SOLID:s.Polygon==MaterialPolygon::Wireframe?Ogre::PM_WIREFRAME:Ogre::PM_POINTS;
            block.mDepthBiasConstant=s.ConstantBias; block.mDepthBiasSlopeScale=s.SlopeBias; d.setMacroblock(block);
        }
        void ApplyBlend(Ogre::HlmsDatablock& d,MaterialBlend b)
        {
            ValidateBlend(b); Ogre::HlmsBlendblock block=*d.getBlendblock();
            switch(b) {
            case MaterialBlend::Opaque: block.setBlendType(Ogre::SBT_REPLACE); break;
            case MaterialBlend::Alpha: block.setBlendType(Ogre::SBT_TRANSPARENT_ALPHA); break;
            case MaterialBlend::Additive: block.setBlendType(Ogre::SBT_ADD); break;
            case MaterialBlend::Modulate: block.setBlendType(Ogre::SBT_MODULATE); break;
            }
            d.setBlendblock(block);
        }
        void ValidateWorkflowSlot(Ogre::HlmsPbsDatablock& d,MaterialTexture slot)
        {
            ValidateMaterialSlot(slot); bool metallic=d.getWorkflow()==Ogre::HlmsPbsDatablock::MetallicWorkflow;
            if((slot==MaterialTexture::Metalness && !metallic) || (slot==MaterialTexture::Specular && metallic)) throw std::invalid_argument("Texture slot does not match workflow");
        }
        template<typename D> void ApplyClearCoat(D& datablock,float weight,float roughness)
        {
            if constexpr (requires { datablock.setClearCoat(weight); datablock.setClearCoatRoughness(roughness); }) {
                if ((datablock.getBrdf() & Ogre::PbsBrdf::BRDF_MASK)!=Ogre::PbsBrdf::Default) {
                    if (weight==0.f) return;
                    throw std::logic_error("PBS clear coat requires the default BRDF");
                }
                datablock.setClearCoatRoughness(roughness);
                datablock.setClearCoat(weight);
            } else if (weight!=0.f) throw std::logic_error("Ogre PBS clear coat unavailable");
        }
        template<typename D> bool HasClearCoat(const D& datablock)
        {
            if constexpr (requires { datablock.getClearCoat(); }) return datablock.getClearCoat()>0.f;
            return false;
        }
        template<typename D> void ApplyAlphaHashing(D& datablock,bool enabled)
        {
            if constexpr (requires { datablock.setAlphaHashing(enabled); }) datablock.setAlphaHashing(enabled);
            else if (enabled) throw std::logic_error("Ogre alpha hashing unavailable");
        }
        template<typename Blendblock>
        void ApplyAlphaToCoverage(Blendblock& blend, AlphaToCoverage coverage)
        {
            if constexpr (requires {
                blend.mAlphaToCoverage = Blendblock::A2cDisabled;
                Blendblock::A2cEnabled;
                Blendblock::A2cEnabledMsaaOnly;
            }) {
                switch (coverage) {
                case AlphaToCoverage::Disabled: blend.mAlphaToCoverage=Blendblock::A2cDisabled; break;
                case AlphaToCoverage::MSAAOnly: blend.mAlphaToCoverage=Blendblock::A2cEnabledMsaaOnly; break;
                case AlphaToCoverage::Always: blend.mAlphaToCoverage=Blendblock::A2cEnabled; break;
                }
            } else {
                // Ogre 3.0 exposes a single enable flag without a separate MSAA-only mode.
                blend.mAlphaToCoverageEnabled=coverage!=AlphaToCoverage::Disabled;
            }
        }
        template<typename Datablock>
        void ApplyAlphaTest(Datablock& datablock, const AlphaTestSettings& settings)
        {
            ValidateAlphaTest(settings);
            auto blend=*datablock.getBlendblock();
            ApplyAlphaToCoverage(blend,settings.Coverage);
            ApplyAlphaHashing(datablock,settings.Hashing);
            datablock.setAlphaTest(Compare(settings.Compare),settings.ShadowCasterOnly);
            datablock.setAlphaTestThreshold(settings.Threshold);
            datablock.setBlendblock(blend);
        }
        void ValidateColor(const MaterialColor& c)
        { for (float v : {c.R,c.G,c.B,c.A}) if (!std::isfinite(v) || v < 0) throw std::invalid_argument("Invalid material color"); }
    }
    OgrePBSMaterial::OgrePBSMaterial(Ogre::HlmsDatablock* native) : OgreMaterial(native)
    { if (!dynamic_cast<Ogre::HlmsPbsDatablock*>(native)) throw std::invalid_argument("Expected PBS datablock"); }
    Ogre::HlmsPbsDatablock& OgrePBSMaterial::Native() const { return static_cast<Ogre::HlmsPbsDatablock&>(*m_Datablock); }
    void OgrePBSMaterial::SetColor(const MaterialColor& c) { ValidateColor(c); Native().setDiffuse(Ogre::Vector3(c.R,c.G,c.B)); }
    void OgrePBSMaterial::SetRoughness(float value)
    { if (!(value > 0 && value <= 1)) throw std::invalid_argument("Roughness must be in (0,1]"); Native().setRoughness(value); }
    void OgrePBSMaterial::SetMetalness(float value)
    { if (!(value >= 0 && value <= 1)) throw std::invalid_argument("Metalness must be in [0,1]"); if (Native().getWorkflow() != Ogre::HlmsPbsDatablock::MetallicWorkflow) throw std::logic_error("Metalness requires metallic workflow"); Native().setMetalness(value); }
    void OgrePBSMaterial::SetReceiveShadows(bool enabled) { Native().setReceiveShadows(enabled); }
    void OgrePBSMaterial::SetTexture(MaterialTexture slot, const std::string& name) { ValidateWorkflowSlot(Native(),slot); Native().setTexture(Slot(slot),Ogre::String(name)); }
    void OgrePBSMaterial::SetTexture(MaterialTexture slot, Texture& texture)
    { ValidateWorkflowSlot(Native(),slot);
        auto* native=dynamic_cast<OgreTexture&>(texture).GetOgreTexture();
        if (slot==MaterialTexture::Reflection) {
            if (native->getTextureType()!=Ogre::TextureTypes::TypeCube || Native().getCubemapProbe()) throw std::invalid_argument("Reflection slot requires cubemap and no bound manual probe");
        } else if (!native->hasAutomaticBatching() && native->getTextureType()!=Ogre::TextureTypes::Type2DArray)
            throw std::invalid_argument("PBS surface texture requires pooled 2D or 2D array");
        static_cast<Ogre::HlmsPbsBaseTextureDatablock&>(Native()).setTexture(Slot(slot),native); }
    void OgrePBSMaterial::SetWorkflow(MaterialWorkflow mode)
    {
        switch (mode)
        {
        case MaterialWorkflow::Metallic: Native().setWorkflow(Ogre::HlmsPbsDatablock::MetallicWorkflow); break;
        case MaterialWorkflow::Specular: Native().setWorkflow(Ogre::HlmsPbsDatablock::SpecularWorkflow); break;
        case MaterialWorkflow::SpecularAsFresnel: Native().setWorkflow(Ogre::HlmsPbsDatablock::SpecularAsFresnelWorkflow); break;
        default: throw std::invalid_argument("Unknown PBS workflow");
        }
    }
    void OgrePBSMaterial::SetSpecularColor(const MaterialColor& c) { ValidateColor(c); Native().setSpecular(Ogre::Vector3(c.R,c.G,c.B)); }
    void OgrePBSMaterial::SetEmissiveColor(const MaterialColor& c) { ValidateColor(c); Native().setEmissive(Ogre::Vector3(c.R,c.G,c.B)); }
    void OgrePBSMaterial::SetNormalMapStrength(float weight)
    { if (!std::isfinite(weight) || weight < 0) throw std::invalid_argument("Invalid normal map strength"); Native().setNormalMapWeight(weight); }
    void OgrePBSMaterial::SetTransparency(float opacity, MaterialTransparency mode)
    {
        if (!(opacity >= 0 && opacity <= 1)) throw std::invalid_argument("Invalid opacity");
        switch (mode)
        {
        case MaterialTransparency::Opaque: Native().setTransparency(1.0f,Ogre::HlmsPbsDatablock::None); break;
        case MaterialTransparency::Transparent: Native().setTransparency(opacity,Ogre::HlmsPbsDatablock::Transparent); break;
        case MaterialTransparency::Fade: Native().setTransparency(opacity,Ogre::HlmsPbsDatablock::Fade); break;
        default: throw std::invalid_argument("Unknown transparency mode");
        }
    }
    void OgrePBSMaterial::SetClearCoat(float weight,float roughness)
    {
        ValidateClearCoat(weight,roughness);
        ApplyClearCoat(Native(),weight,roughness);
    }
    void OgrePBSMaterial::SetRefraction(float opacity,float strength)
    {
        if (!(opacity>=0.f && opacity<=1.f) || !std::isfinite(strength))
            throw std::invalid_argument("Invalid PBS refraction settings");
        Native().setRefractionStrength(strength);
        Native().setTransparency(opacity,Ogre::HlmsPbsDatablock::Refractive);
    }
    OgreUnlitMaterial::OgreUnlitMaterial(Ogre::HlmsDatablock* native) : OgreMaterial(native)
    { if (!dynamic_cast<Ogre::HlmsUnlitDatablock*>(native)) throw std::invalid_argument("Expected Unlit datablock"); }
    Ogre::HlmsUnlitDatablock& OgreUnlitMaterial::Native() const { return static_cast<Ogre::HlmsUnlitDatablock&>(*m_Datablock); }
    void OgreUnlitMaterial::SetColor(const MaterialColor& c) { ValidateColor(c); Native().setUseColour(true); Native().setColour(Ogre::ColourValue(c.R,c.G,c.B,c.A)); }
    void OgreUnlitMaterial::SetUseColor(bool enabled) { Native().setUseColour(enabled); }
    void OgreUnlitMaterial::SetTexture(MaterialTexture slot, const std::string& name)
    { if (slot != MaterialTexture::BaseColor) throw std::invalid_argument("Unsupported unlit texture slot"); Native().setTexture(0,Ogre::String(name)); }
    void OgreUnlitMaterial::SetTexture(MaterialTexture slot, Texture& texture)
    { if (slot != MaterialTexture::BaseColor) throw std::invalid_argument("Unsupported unlit texture slot"); SetTextureLayer(0,texture); }
    void OgreUnlitMaterial::SetTextureLayer(std::uint8_t layer, Texture& texture)
    { if (layer >= 16) throw std::invalid_argument("Unlit texture layer out of range"); static_cast<Ogre::HlmsUnlitBaseTextureDatablock&>(Native()).setTexture(layer,dynamic_cast<OgreTexture&>(texture).GetOgreTexture()); }
    void OgrePBSMaterial::SetRasterSettings(const MaterialRasterSettings& s)
    { ValidateRaster(s); ApplyRaster(Native(),s); }
    void OgrePBSMaterial::SetBlend(MaterialBlend b)
    { ValidateBlend(b); ApplyBlend(Native(),b); }
    void OgrePBSMaterial::SetAlphaTest(const AlphaTestSettings& s)
    { ApplyAlphaTest(Native(),s); }
    void OgrePBSMaterial::SetFresnel(const MaterialColor& c, bool separate)
    { for(float v:{c.R,c.G,c.B}) if(!(v>=0 && v<=1)) throw std::invalid_argument("Invalid Fresnel"); if(Native().getWorkflow()==Ogre::HlmsPbsDatablock::MetallicWorkflow) throw std::logic_error("Fresnel requires specular workflow"); Native().setFresnel(Ogre::Vector3(c.R,c.G,c.B),separate); }
    void OgrePBSMaterial::SetTwoSidedLighting(bool enabled)
    {  Native().setTwoSidedLighting(enabled); }
    void OgrePBSMaterial::SetEmissiveAsLightmap(bool enabled)
    {  Native().setUseEmissiveAsLightmap(enabled); }
    void OgrePBSMaterial::SetDetailMapSettings(std::uint8_t layer, const DetailMapSettings& s)
    { ValidateDetail(layer,s); Native().setDetailMapWeight(layer,s.Weight); Native().setDetailNormalWeight(layer,s.NormalWeight); Native().setDetailMapOffsetScale(layer,Ogre::Vector4(s.OffsetU,s.OffsetV,s.ScaleU,s.ScaleV)); }
    void OgrePBSMaterial::RemoveTexture(MaterialTexture slot)
    { ValidateMaterialSlot(slot); ValidateWorkflowSlot(Native(),slot); if(slot==MaterialTexture::Reflection && Native().getCubemapProbe()) throw std::logic_error("Clear manual probe before removing reflection texture"); static_cast<Ogre::HlmsPbsBaseTextureDatablock&>(Native()).setTexture(Slot(slot),static_cast<Ogre::TextureGpu*>(nullptr)); }
    void OgrePBSMaterial::SetTextureUVSource(MaterialTexture slot, std::uint8_t uv)
    { ValidateMaterialSlot(slot); if(uv>=8 || slot==MaterialTexture::Reflection) throw std::invalid_argument("Invalid UV source"); ValidateWorkflowSlot(Native(),slot); Native().setTextureUvSource(Slot(slot),uv); }
    void OgrePBSMaterial::SetSampler(MaterialTexture slot, const SamplerSettings& s)
    { ValidateMaterialSlot(slot); ValidateSampler(s); ValidateWorkflowSlot(Native(),slot); static_cast<Ogre::HlmsPbsBaseTextureDatablock&>(Native()).setSamplerblock(Slot(slot),Sampler(s)); }
    void OgreUnlitMaterial::SetRasterSettings(const MaterialRasterSettings& s)
    { ValidateRaster(s); ApplyRaster(Native(),s); }
    void OgreUnlitMaterial::SetBlend(MaterialBlend b)
    { ValidateBlend(b); ApplyBlend(Native(),b); }
    void OgreUnlitMaterial::SetAlphaTest(const AlphaTestSettings& s)
    { ApplyAlphaTest(Native(),s); }
    void OgreUnlitMaterial::RemoveTextureLayer(std::uint8_t layer)
    { if(layer>=16) throw std::invalid_argument("Invalid layer"); static_cast<Ogre::HlmsUnlitBaseTextureDatablock&>(Native()).setTexture(layer,static_cast<Ogre::TextureGpu*>(nullptr)); }
    void OgreUnlitMaterial::SetLayerUVSource(std::uint8_t layer, std::uint8_t uv)
    { if(layer>=16 || uv>=8) throw std::invalid_argument("Invalid layer or UV source"); Native().setTextureUvSource(layer,uv); }
    void OgreUnlitMaterial::SetLayerUVTransform(std::uint8_t layer, const MaterialUVTransform& s)
    { ValidateUVTransform(layer,s); Native().setEnableAnimationMatrix(layer,s.Enabled); if(s.Enabled) { Ogre::Matrix4 matrix=Ogre::Matrix4::IDENTITY; matrix[0][0]=s.ScaleU; matrix[1][1]=s.ScaleV; matrix[0][3]=s.OffsetU; matrix[1][3]=s.OffsetV; Native().setAnimationMatrix(layer,matrix); } }
    void OgreUnlitMaterial::SetLayerSampler(std::uint8_t layer, const SamplerSettings& s)
    { if(layer>=16) throw std::invalid_argument("Invalid layer"); ValidateSampler(s); static_cast<Ogre::HlmsUnlitBaseTextureDatablock&>(Native()).setSamplerblock(layer,Sampler(s)); }
    void OgrePBSMaterial::SetBRDF(MaterialBRDF mode)
    {
        ValidateBRDF(mode);
        if (mode!=MaterialBRDF::Default && HasClearCoat(Native()))
            throw std::logic_error("Disable clear coat before changing the PBS BRDF");
        switch(mode) {
        case MaterialBRDF::Default: Native().setBrdf(Ogre::PbsBrdf::Default); break;
        case MaterialBRDF::CookTorrance: Native().setBrdf(Ogre::PbsBrdf::CookTorrance); break;
        case MaterialBRDF::BlinnPhong: Native().setBrdf(Ogre::PbsBrdf::BlinnPhong); break;
        }
    }
    void OgrePBSMaterial::SetDetailBlend(std::uint8_t layer,TextureLayerBlend mode)
    {
        ValidateLayerBlend(layer,mode,false);
        constexpr Ogre::PbsBlendModes modes[] = {Ogre::PBSM_BLEND_NORMAL_NON_PREMUL,Ogre::PBSM_BLEND_NORMAL_PREMUL,Ogre::PBSM_BLEND_ADD,Ogre::PBSM_BLEND_SUBTRACT,Ogre::PBSM_BLEND_MULTIPLY,Ogre::PBSM_BLEND_MULTIPLY2X,Ogre::PBSM_BLEND_SCREEN,Ogre::PBSM_BLEND_OVERLAY,Ogre::PBSM_BLEND_LIGHTEN,Ogre::PBSM_BLEND_DARKEN,Ogre::PBSM_BLEND_GRAIN_EXTRACT,Ogre::PBSM_BLEND_GRAIN_MERGE,Ogre::PBSM_BLEND_DIFFERENCE};
        Native().setDetailMapBlendMode(layer,modes[static_cast<unsigned>(mode)]);
    }
    void OgreUnlitMaterial::SetLayerBlend(std::uint8_t layer,TextureLayerBlend mode)
    {
        ValidateLayerBlend(layer,mode,true);
        constexpr Ogre::UnlitBlendModes modes[] = {Ogre::UNLIT_BLEND_NORMAL_NON_PREMUL,Ogre::UNLIT_BLEND_NORMAL_PREMUL,Ogre::UNLIT_BLEND_ADD,Ogre::UNLIT_BLEND_SUBTRACT,Ogre::UNLIT_BLEND_MULTIPLY,Ogre::UNLIT_BLEND_MULTIPLY2X,Ogre::UNLIT_BLEND_SCREEN,Ogre::UNLIT_BLEND_OVERLAY,Ogre::UNLIT_BLEND_LIGHTEN,Ogre::UNLIT_BLEND_DARKEN,Ogre::UNLIT_BLEND_GRAIN_EXTRACT,Ogre::UNLIT_BLEND_GRAIN_MERGE,Ogre::UNLIT_BLEND_DIFFERENCE};
        Native().setBlendMode(layer,modes[static_cast<unsigned>(mode)]);
    }
}
