#include "pch.h"
#include "SceneNode.h"
#include "Item.h"
#include <OgreSceneNode.h>
#include <OgreQuaternion.h>
#include <OgreVector3.h>
#include <OgreItem.h>
#include <stdexcept>

namespace plagc
{
    void OgreSceneNode::SetPosition(float x, float y, float z)
    {
        m_Node->setPosition(x, y, z);
    }

    void OgreSceneNode::SetScale(float x, float y, float z)
    {
        m_Node->setScale(x, y, z);
    }

    void OgreSceneNode::SetRotation(float yaw, float pitch, float roll)
    {
        const Ogre::Quaternion orientation = Ogre::Quaternion(Ogre::Radian(Ogre::Degree(yaw)), Ogre::Vector3::UNIT_Y) *
            Ogre::Quaternion(Ogre::Radian(Ogre::Degree(pitch)), Ogre::Vector3::UNIT_X) *
            Ogre::Quaternion(Ogre::Radian(Ogre::Degree(roll)), Ogre::Vector3::UNIT_Z);
        m_Node->setOrientation(orientation);
    }


	void OgreSceneNode::SetOrientation(float w, float x, float y, float z)
	{
		Ogre::Quaternion orientation(w, x, y, z);
		orientation.normalise();
		m_Node->setOrientation(orientation);
	}


	SceneVector3 OgreSceneNode::GetPosition() const
    {
        const Ogre::Vector3 position = m_Node->getPosition();
        return { position.x, position.y, position.z };
    }

    void OgreSceneNode::AttachItem(Item& item)
    {
        auto& ogreItem = dynamic_cast<OgreItem&>(item);
        if (ogreItem.GetOgreSceneManager() != m_Scene)
            throw std::invalid_argument("Cannot attach an item from another scene");
        auto* native = ogreItem.GetOgreItem();
        if (native->getParentSceneNode() == m_Node) return;
        if (native->getParentSceneNode()) throw std::runtime_error("Item is already attached");
        m_Node->attachObject(native);
    }

    void OgreSceneNode::DetachItem(Item& item)
    {
        auto& ogreItem = dynamic_cast<OgreItem&>(item);
        if (ogreItem.GetOgreSceneManager() != m_Scene || ogreItem.GetOgreItem()->getParentSceneNode() != m_Node)
            throw std::invalid_argument("Item is not attached to this node");
        m_Node->detachObject(ogreItem.GetOgreItem());
    }
}
