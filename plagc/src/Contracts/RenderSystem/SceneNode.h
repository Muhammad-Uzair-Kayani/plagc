#pragma once

namespace plagc
{
    class Item;

    struct SceneVector3
    {
        float X = 0.0f;
        float Y = 0.0f;
        float Z = 0.0f;
    };

    class SceneNode
    {
    public:
        virtual ~SceneNode() = default;
        virtual void SetPosition(float x, float y, float z) = 0;
        virtual void SetScale(float x, float y, float z) = 0;
        virtual void SetRotation(float yaw, float pitch, float roll) = 0;
        virtual void SetOrientation(float w, float x, float y, float z) = 0;
        virtual SceneVector3 GetPosition() const = 0;
        virtual void AttachItem(Item& item) = 0;
        virtual void DetachItem(Item& item) = 0;
    };
}
