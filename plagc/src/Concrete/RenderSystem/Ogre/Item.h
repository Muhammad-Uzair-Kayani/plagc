#pragma once
#include "Contracts/RenderSystem/Item.h"

namespace Ogre { class Item; class SceneManager; }

namespace plagc
{
    class OgreItem final : public Item
    {
    public:
        OgreItem(Ogre::Item* item, Ogre::SceneManager* scene) : m_Item(item), m_Scene(scene) {}
        
        void SetMaterial(Material& material) override;
        void SetSubMaterial(std::size_t subItemIndex, Material& material) override;
        void SetCastShadows(bool enabled) override;
        bool GetCastShadows() const override;
        void SetVisible(bool visible) override;
        void SetVisibilityFlags(std::uint32_t flags) override;
        void SetLightMask(std::uint32_t mask) override;
        void SetRenderQueueGroup(std::uint8_t group) override;
        void SetRenderQueueSubGroup(std::uint8_t group) override;
        void SetRenderingDistance(float distance) override;

        Ogre::Item* GetOgreItem() const { return m_Item; }
        Ogre::SceneManager* GetOgreSceneManager() const { return m_Scene; }

    private:

        Ogre::Item* m_Item;
        Ogre::SceneManager* m_Scene;
    };
}
