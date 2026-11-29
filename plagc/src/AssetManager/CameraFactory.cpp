#include "pch.h"
#include "CameraFactory.h"
#include "SceneFactory.h"
#include "RenderingValidation.h"
namespace plagc
{
    using namespace RenderingValidation;
    CameraFactory& CameraFactory::Get() { static CameraFactory instance; return instance; }
    void CameraFactory::Initialize(RenderFrame& frame) { if (m_Frame) throw std::logic_error("Factory already initialized"); m_Frame = &frame; }
    void CameraFactory::RequireInitialized() const { if (!m_Frame || SceneFactory::Get().m_WriteFrame != m_Frame) throw std::logic_error("Factory not initialized or frame not synchronized"); }
    CameraHandle CameraFactory::CreateCamera(SceneHandle scene, const std::string& name, float fov, float nearClip, float farClip)
    { RequireInitialized(); return CameraHandle(scene,SceneFactory::Get().CreateCamera(scene,name,fov,nearClip,farClip)); }
    void CameraFactory::DestroyCamera(CameraHandle h)
    { RequireInitialized(); SceneFactory::Get().DestroyCamera(h.GetScene(),h.AsSceneCamera()); }
    AssetState CameraFactory::GetState(CameraHandle h) const
    { RequireInitialized(); return SceneFactory::Get().GetCameraState(h.GetScene(),h.AsSceneCamera()); }
    AssetStateRef CameraFactory::Configure(CameraHandle h, std::function<void(Camera&)> fn)
    { RequireInitialized(); return SceneFactory::Get().ConfigureCamera(h.GetScene(),h.AsSceneCamera(),std::move(fn)); }
    AssetStateRef CameraFactory::SetPosition(CameraHandle h, float x, float y, float z)
    { Finite({x,y,z}); return Configure(h,[x,y,z](Camera& v) { Finite({x,y,z}); v.SetPosition(x,y,z); }); }
    AssetStateRef CameraFactory::Move(CameraHandle h, float x, float y, float z)
    { Finite({x,y,z}); return Configure(h,[x,y,z](Camera& v) { Finite({x,y,z}); v.Move(x,y,z); }); }
    AssetStateRef CameraFactory::MoveRelative(CameraHandle h, float x, float y, float z)
    { Finite({x,y,z}); return Configure(h,[x,y,z](Camera& v) { Finite({x,y,z}); v.MoveRelative(x,y,z); }); }
    AssetStateRef CameraFactory::LookAt(CameraHandle h, float x, float y, float z)
    { Finite({x,y,z}); return Configure(h,[x,y,z](Camera& v) { Finite({x,y,z}); v.LookAt(x,y,z); }); }
    AssetStateRef CameraFactory::SetDirection(CameraHandle h, float x, float y, float z)
    { Direction(x,y,z); return Configure(h,[x,y,z](Camera& v) { Direction(x,y,z); v.SetDirection(x,y,z); }); }
    AssetStateRef CameraFactory::Yaw(CameraHandle h, float degrees)
    { Finite({degrees}); return Configure(h,[degrees](Camera& v) { Finite({degrees}); v.Yaw(degrees); }); }
    AssetStateRef CameraFactory::Pitch(CameraHandle h, float degrees)
    { Finite({degrees}); return Configure(h,[degrees](Camera& v) { Finite({degrees}); v.Pitch(degrees); }); }
    AssetStateRef CameraFactory::SetPerspective(CameraHandle h, float fov, float aspect, float nearClip, float farClip)
    { Positive({aspect}); Clip(nearClip,farClip,true); if (!(fov>0 && fov<179)) throw std::invalid_argument("Invalid FOV"); return Configure(h,[fov,aspect,nearClip,farClip](Camera& v) { Positive({aspect}); Clip(nearClip,farClip,true); if (!(fov>0 && fov<179)) throw std::invalid_argument("Invalid FOV"); v.SetPerspective(fov,aspect,nearClip,farClip); }); }
    AssetStateRef CameraFactory::SetOrthographic(CameraHandle h, float width, float height, float nearClip, float farClip)
    { Positive({width,height}); Clip(nearClip,farClip,false); return Configure(h,[width,height,nearClip,farClip](Camera& v) { Positive({width,height}); Clip(nearClip,farClip,false); v.SetOrthographic(width,height,nearClip,farClip); }); }
    AssetStateRef CameraFactory::SetAspectRatio(CameraHandle h, float aspect)
    { Positive({aspect}); return Configure(h,[aspect](Camera& v) { Positive({aspect}); v.SetAspectRatio(aspect); }); }
    AssetStateRef CameraFactory::SetAutoAspectRatio(CameraHandle h, bool enabled)
    {  return Configure(h,[enabled](Camera& v) { v.SetAutoAspectRatio(enabled); }); }
}
