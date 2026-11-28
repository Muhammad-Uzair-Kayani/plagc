#pragma once

#include "AssetManager/SceneFactory.h"

// Temporary Sandbox-only controller. Owns no camera or renderer objects.
class CameraController
{
public:
    void Initialize(plagc::SceneHandle scene, plagc::SceneCameraHandle camera,
        const plagc::CameraVector3& position, const plagc::CameraVector3& direction);

    void OnUpdate(float dt);

private:
    void SubmitTransform();

    plagc::SceneHandle m_Scene = plagc::InvalidScene;
    plagc::SceneCameraHandle m_Camera = plagc::InvalidSceneCamera;
    plagc::CameraVector3 m_Position{};
    float m_Yaw = 0.0f;
    float m_Pitch = 0.0f;
    bool m_MouseLookActive = false;
    long m_MouseCenterX = 0;
    long m_MouseCenterY = 0;
};
