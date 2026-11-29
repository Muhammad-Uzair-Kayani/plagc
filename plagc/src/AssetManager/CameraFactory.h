#pragma once
#include "TypedSceneHandle.h"
#include "AssetState.h"
#include "Contracts/RenderSystem/Camera.h"
#include <functional>
#include <string>
namespace plagc
{
    class RenderFrame;
    class CameraFactory final
    {
    public:
        static CameraFactory& Get();
        CameraFactory(const CameraFactory&) = delete;
        CameraFactory& operator=(const CameraFactory&) = delete;
        void Initialize(RenderFrame& frame);
        void Shutdown() noexcept { m_Frame = nullptr; }
        void SetWriteFrame(RenderFrame& frame) { m_Frame = &frame; }
        CameraHandle CreateCamera(SceneHandle scene, const std::string& name, float fov = 60.0f, float nearClip = 0.1f, float farClip = 1000.0f);
        void DestroyCamera(CameraHandle handle);
        AssetState GetState(CameraHandle handle) const;
        AssetStateRef SetPosition(CameraHandle handle, float x, float y, float z);
        AssetStateRef Move(CameraHandle handle, float x, float y, float z);
        AssetStateRef MoveRelative(CameraHandle handle, float x, float y, float z);
        AssetStateRef LookAt(CameraHandle handle, float x, float y, float z);
        AssetStateRef SetDirection(CameraHandle handle, float x, float y, float z);
        AssetStateRef Yaw(CameraHandle handle, float degrees);
        AssetStateRef Pitch(CameraHandle handle, float degrees);
        AssetStateRef SetPerspective(CameraHandle handle, float fov, float aspect, float nearClip, float farClip);
        AssetStateRef SetOrthographic(CameraHandle handle, float width, float height, float nearClip, float farClip);
        AssetStateRef SetAspectRatio(CameraHandle handle, float aspect);
        AssetStateRef SetAutoAspectRatio(CameraHandle handle, bool enabled);
    private:
        CameraFactory() = default;
        void RequireInitialized() const;
        AssetStateRef Configure(CameraHandle handle, std::function<void(Camera&)> fn);
        RenderFrame* m_Frame = nullptr;
    };
}
