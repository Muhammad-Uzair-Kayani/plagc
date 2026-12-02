#pragma once
#include "Contracts/RenderSystem/SceneNode.h"

namespace Ogre { class SceneNode; class SceneManager; }

namespace plagc
{
    class OgreSceneNode final : public SceneNode
    {
    public:
        
        OgreSceneNode(Ogre::SceneNode* node, Ogre::SceneManager* scene) : m_Node(node), m_Scene(scene) {}

        void SetPosition(float x, float y, float z) override;
        void SetScale(float x, float y, float z) override;
        void SetRotation(float yaw, float pitch, float roll) override;
        void SetOrientation(float w, float x, float y, float z) override;        
        SceneVector3 GetPosition() const override;
        void AttachItem(Item& item) override;
        void DetachItem(Item& item) override;

    private:
        Ogre::SceneNode* m_Node;
        Ogre::SceneManager* m_Scene;
    };
}
