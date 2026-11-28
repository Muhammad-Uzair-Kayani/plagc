#include "pch.h"
#include "Material.h"
#include "Texture.h"
#include <OgreHlmsPbsDatablock.h>
#include <OgreColourValue.h>
#include <OgreVector3.h>
#include <OgreHlmsUnlitDatablock.h>
#include <stdexcept>

namespace plagc
{
	void OgreMaterial::SetColor(const MaterialColor& color)
	{
		switch (m_Type)
		{
		case MaterialType::Unlit:
		{
			auto& unlit = dynamic_cast<Ogre::HlmsUnlitDatablock&>(*m_Datablock);
			unlit.setUseColour(true);
			unlit.setColour(Ogre::ColourValue(color.R, color.G, color.B, color.A));
			break;
		}
		case MaterialType::PBS:
		{
			auto& pbs = dynamic_cast<Ogre::HlmsPbsDatablock&>(*m_Datablock);
			pbs.setDiffuse(Ogre::Vector3(color.R, color.G, color.B));
			break;
		}
		default:
			throw std::invalid_argument("Unsupported material type");
		}
	}

	void OgreMaterial::SetRoughness(float roughness)
	{
		if (m_Type != MaterialType::PBS)
			throw std::runtime_error("Roughness is supported only for PBS");
		if (roughness <= 0.0f || roughness > 1.0f)
			throw std::invalid_argument("Roughness must be in (0, 1]");

		auto& pbs = dynamic_cast<Ogre::HlmsPbsDatablock&>(*m_Datablock);
		pbs.setRoughness(roughness);
	}

	void OgreMaterial::SetMetalness(float metalness)
	{
		if (m_Type != MaterialType::PBS)
			throw std::runtime_error("Metalness is supported only for PBS");
		if (metalness < 0.0f || metalness > 1.0f)
			throw std::invalid_argument("Metalness must be in [0, 1]");

		auto& pbs = dynamic_cast<Ogre::HlmsPbsDatablock&>(*m_Datablock);
		pbs.setMetalness(metalness);
	}

    void OgreMaterial::SetReceiveShadows(bool enabled)
    {
        if (m_Type != MaterialType::PBS)
            throw std::runtime_error("ReceiveShadows is supported only for PBS materials");
        static_cast<Ogre::HlmsPbsDatablock*>(m_Datablock)->setReceiveShadows(enabled);
    }

	void OgreMaterial::SetTexture(MaterialTexture slot, const std::string& filename)
	{
		if (m_Type == MaterialType::Unlit)
		{
			if (slot != MaterialTexture::BaseColor)
				throw std::runtime_error("Unsupported Unlit texture slot");

			auto& unlit = dynamic_cast<Ogre::HlmsUnlitDatablock&>(*m_Datablock);
			unlit.setTexture(0, Ogre::String(filename));
			return;
		}
		if (m_Type != MaterialType::PBS)
			throw std::invalid_argument("Unsupported material type");

		auto& pbs = dynamic_cast<Ogre::HlmsPbsDatablock&>(*m_Datablock);
		Ogre::PbsTextureTypes ogreSlot;
		switch (slot)
		{
		case MaterialTexture::BaseColor: ogreSlot = Ogre::PBSM_DIFFUSE; break;
		case MaterialTexture::Normal:    ogreSlot = Ogre::PBSM_NORMAL; break;
		case MaterialTexture::Roughness: ogreSlot = Ogre::PBSM_ROUGHNESS; break;
		case MaterialTexture::Metalness: ogreSlot = Ogre::PBSM_METALLIC; break;
		default: throw std::invalid_argument("Unsupported texture slot");
		}
		pbs.setTexture(ogreSlot, Ogre::String(filename));
	}
    void OgreMaterial::SetTexture(MaterialTexture slot, Texture& texture)
    {
        auto* native = dynamic_cast<OgreTexture&>(texture).GetOgreTexture();
        if (m_Type == MaterialType::Unlit)
        {
            if (slot != MaterialTexture::BaseColor)
                throw std::runtime_error("Unsupported Unlit texture slot");
            dynamic_cast<Ogre::HlmsUnlitBaseTextureDatablock&>(*m_Datablock).setTexture(0, native);
            return;
        }
        if (m_Type != MaterialType::PBS) throw std::invalid_argument("Unsupported material type");
        Ogre::PbsTextureTypes ogreSlot;
        switch (slot)
        {
        case MaterialTexture::BaseColor: ogreSlot = Ogre::PBSM_DIFFUSE; break;
        case MaterialTexture::Normal:    ogreSlot = Ogre::PBSM_NORMAL; break;
        case MaterialTexture::Roughness: ogreSlot = Ogre::PBSM_ROUGHNESS; break;
        case MaterialTexture::Metalness: ogreSlot = Ogre::PBSM_METALLIC; break;
        default: throw std::invalid_argument("Unsupported texture slot");
        }
        dynamic_cast<Ogre::HlmsPbsBaseTextureDatablock&>(*m_Datablock).setTexture(ogreSlot, native);
    }
}
