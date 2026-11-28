#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>
#ifdef _MSC_VER
#pragma comment(lib, "User32.lib")
#endif

#include "CameraController.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace
{
    bool IsKeyPressed(int key)
    {
        return (GetAsyncKeyState(key) & 0x8000) != 0;
    }

    HWND GetFocusedSandboxWindow()
    {
        DWORD processId = 0;
        const HWND window = GetForegroundWindow();
        if (!window) return nullptr;
        GetWindowThreadProcessId(window, &processId);
        return processId == GetCurrentProcessId() ? window : nullptr;
    }

    constexpr float MoveSpeed = 5.0f;
    constexpr float LookSpeed = 90.0f * std::numbers::pi_v<float> / 180.0f;
    constexpr float MouseSensitivity = 0.15f * std::numbers::pi_v<float> / 180.0f;
    constexpr float PitchLimit = 89.0f * std::numbers::pi_v<float> / 180.0f;
}

void CameraController::Initialize(plagc::SceneHandle scene,
    plagc::SceneCameraHandle camera, const plagc::CameraVector3& position,
    const plagc::CameraVector3& direction)
{
    m_Scene = scene;
    m_Camera = camera;
    m_Position = position;
    m_MouseLookActive = false;
    m_Yaw = std::atan2(-direction.X, -direction.Z);
    m_Pitch = std::clamp(std::atan2(direction.Y,
        std::hypot(direction.X, direction.Z)), -PitchLimit, PitchLimit);
    SubmitTransform();
}

void CameraController::SubmitTransform()
{
    const float cp = std::cos(m_Pitch);
    const plagc::CameraVector3 direction{
        -std::sin(m_Yaw) * cp,
        std::sin(m_Pitch),
        -std::cos(m_Yaw) * cp
    };

    // Submits SetSceneCameraTransformCommand through the existing factory.
    plagc::SceneFactory::Get().SetCameraTransform(
        m_Scene, m_Camera, m_Position, direction);
}

void CameraController::OnUpdate(float dt)
{
    const HWND window = GetFocusedSandboxWindow();
    if (m_Scene == plagc::InvalidScene ||
        m_Camera == plagc::InvalidSceneCamera || !window)
    {
        m_MouseLookActive = false;
        return;
    }

    // Hold the right mouse button to look around. Recenter so the cursor
    // cannot hit a screen edge. Reset the first sample on capture/focus changes.
    float mouseYaw = 0.0f, mousePitch = 0.0f;
    if (IsKeyPressed(VK_RBUTTON))
    {
        RECT rect{};
        POINT cursor{};
        if (GetClientRect(window, &rect) && GetCursorPos(&cursor))
        {
            POINT center{ (rect.left + rect.right) / 2,
                          (rect.top + rect.bottom) / 2 };
            if (rect.right > rect.left && rect.bottom > rect.top &&
                ClientToScreen(window, &center))
            {
                if (m_MouseLookActive && center.x == m_MouseCenterX &&
                    center.y == m_MouseCenterY)
                {
                    mouseYaw = -float(cursor.x - center.x) * MouseSensitivity;
                    mousePitch = -float(cursor.y - center.y) * MouseSensitivity;
                }
                m_MouseLookActive = SetCursorPos(center.x, center.y) != 0;
                m_MouseCenterX = center.x;
                m_MouseCenterY = center.y;
                if (!m_MouseLookActive) mouseYaw = mousePitch = 0.0f;
            }
            else m_MouseLookActive = false;
        }
        else m_MouseLookActive = false;
    }
    else m_MouseLookActive = false;

    // Avoid a large jump after a breakpoint or window stall.
    dt = std::clamp(dt, 0.0f, 0.1f);
    if (dt == 0.0f && mouseYaw == 0.0f && mousePitch == 0.0f) return;

    const float yaw = float(IsKeyPressed(VK_LEFT)) - float(IsKeyPressed(VK_RIGHT));
    const float pitch = float(IsKeyPressed(VK_UP)) - float(IsKeyPressed(VK_DOWN));
    const float forward = float(IsKeyPressed('W')) - float(IsKeyPressed('S'));
    const float right = float(IsKeyPressed('D')) - float(IsKeyPressed('A'));
    const float up = float(IsKeyPressed(VK_SPACE)) - float(IsKeyPressed(VK_CONTROL));

    if (yaw == 0.0f && pitch == 0.0f && forward == 0.0f &&
        right == 0.0f && up == 0.0f &&
        mouseYaw == 0.0f && mousePitch == 0.0f) return;

    m_Yaw = std::remainder(m_Yaw + yaw * LookSpeed * dt + mouseYaw,
        2.0f * std::numbers::pi_v<float>);
    m_Pitch = std::clamp(m_Pitch + pitch * LookSpeed * dt + mousePitch, -PitchLimit, PitchLimit);

    const float sy = std::sin(m_Yaw), cy = std::cos(m_Yaw);
    const float sp = std::sin(m_Pitch), cp = std::cos(m_Pitch);
    // Move in the camera's look direction; strafe horizontally.
    const float x = -sy * cp * forward + cy * right;
    const float y = sp * forward + up;
    const float z = -cy * cp * forward - sy * right;
    const float length = std::sqrt(x*x + y*y + z*z);
    if (length > 0.0f)
    {
        const float speed = MoveSpeed * (IsKeyPressed(VK_SHIFT) ? 2.0f : 1.0f);
        const float distance = speed * dt / length;
        m_Position.X += x * distance;
        m_Position.Y += y * distance;
        m_Position.Z += z * distance;
    }

    SubmitTransform();
}
