#pragma once
#include "Contracts/RenderSystem/Texture.h"
#include <utility>
#include <OgreTextureGpu.h>

namespace Ogre { class TextureGpu; }

namespace plagc
{
    class OgreTexture final : public Texture
    {
    public:
        OgreTexture(std::string name, Ogre::TextureGpu* texture, bool renderTarget=false, bool lookup=false) : m_Name(std::move(name)), m_Texture(texture), m_RenderTarget(renderTarget), m_Lookup(lookup) {}
        
        const std::string& GetName() const override { return m_Name; }

        TextureMetadata GetMetadata() const override {
            auto type=m_Texture->getTextureType();
            auto kind=type==Ogre::TextureTypes::TypeCube?TextureKind::Cubemap:type==Ogre::TextureTypes::Type2DArray?TextureKind::Texture2DArray:TextureKind::Texture2D;
            return {m_Lookup?TextureKind::Lookup2D:kind,m_Texture->getWidth(),m_Texture->getHeight(),m_Texture->getDepthOrSlices(),m_Texture->getNumMipmaps(),m_RenderTarget};
        }
        Ogre::TextureGpu* GetOgreTexture() const { return m_Texture; }
    private:
        std::string m_Name;
        Ogre::TextureGpu* m_Texture;
        bool m_RenderTarget, m_Lookup;
    };
}
