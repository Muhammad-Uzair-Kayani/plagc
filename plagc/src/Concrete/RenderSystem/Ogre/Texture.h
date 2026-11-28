#pragma once
#include "Contracts/RenderSystem/Texture.h"
#include <utility>

namespace Ogre { class TextureGpu; }

namespace plagc
{
    class OgreTexture final : public Texture
    {
    public:
        OgreTexture(std::string name, Ogre::TextureGpu* texture) : m_Name(std::move(name)), m_Texture(texture) {}
        const std::string& GetName() const override { return m_Name; }
        Ogre::TextureGpu* GetOgreTexture() const { return m_Texture; }
    private:
        std::string m_Name;
        Ogre::TextureGpu* m_Texture;
    };
}
