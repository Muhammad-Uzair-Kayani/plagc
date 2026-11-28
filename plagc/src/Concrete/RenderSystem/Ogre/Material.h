#pragma once
#include "Contracts/RenderSystem/Material.h"

namespace Ogre { class HlmsDatablock; }

namespace plagc
{
    class OgreMaterial final : public Material
    {
    public:
        OgreMaterial(MaterialType type, Ogre::HlmsDatablock* datablock) : m_Type(type), m_Datablock(datablock) {}
        MaterialType GetType() const override { return m_Type; }
        void SetColor(const MaterialColor& color) override;
        void SetRoughness(float roughness) override;
        void SetMetalness(float metalness) override;
        void SetReceiveShadows(bool enabled) override;
        void SetTexture(MaterialTexture slot, const std::string& filename) override;
        void SetTexture(MaterialTexture slot, Texture& texture) override;
        Ogre::HlmsDatablock* GetOgreDatablock() const { return m_Datablock; }
    private:
        MaterialType m_Type;
        Ogre::HlmsDatablock* m_Datablock;
    };
}
