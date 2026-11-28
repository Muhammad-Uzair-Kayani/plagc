#include "pch.h"
#include "Item.h"
#include "Material.h"
#include <OgreItem.h>
#include <OgreSubItem.h>
#include <stdexcept>

namespace plagc
{
    void OgreItem::SetMaterial(Material& material)
    {
        m_Item->setDatablock(dynamic_cast<OgreMaterial&>(material).GetOgreDatablock());
    }

    void OgreItem::SetSubMaterial(std::size_t subItemIndex, Material& material)
    {
        Ogre::Item* item = m_Item;
        if (subItemIndex >= item->getNumSubItems()) throw std::out_of_range("SubItem index out of range");
        item->getSubItem(subItemIndex)->setDatablock(dynamic_cast<OgreMaterial&>(material).GetOgreDatablock());
    }

    void OgreItem::SetCastShadows(bool enabled)
    {
        m_Item->setCastShadows(enabled);
    }

    bool OgreItem::GetCastShadows() const
    {
        return m_Item->getCastShadows();
    }
}
