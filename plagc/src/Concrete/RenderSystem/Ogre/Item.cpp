#include "pch.h"
#include "Item.h"
#include "Material.h"
#include <OgreItem.h>
#include <OgreSubItem.h>
#include <stdexcept>
#include <cmath>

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
    void OgreItem::SetVisible(bool visible) {  m_Item->setVisible(visible); }
    void OgreItem::SetVisibilityFlags(std::uint32_t flags) {  m_Item->setVisibilityFlags(flags); }
    void OgreItem::SetLightMask(std::uint32_t mask) {  m_Item->setLightMask(mask); }
    void OgreItem::SetRenderQueueGroup(std::uint8_t group) {  m_Item->setRenderQueueGroup(group); }
    void OgreItem::SetRenderQueueSubGroup(std::uint8_t group) {  for (std::size_t i=0;i<m_Item->getNumSubItems();++i) m_Item->getSubItem(i)->setRenderQueueSubGroup(group); }
    void OgreItem::SetRenderingDistance(float distance) { if (!std::isfinite(distance) || distance < 0) throw std::invalid_argument("Invalid rendering distance"); m_Item->setRenderingDistance(distance); }

}
