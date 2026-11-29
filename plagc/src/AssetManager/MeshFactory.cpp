#include "pch.h"
#include "MeshFactory.h"
#include "ResourceFactory.h"
namespace plagc
{
    MeshFactory& MeshFactory::Get() { static MeshFactory instance; return instance; }
    void MeshFactory::Initialize(RenderFrame& frame) { if (m_Frame) throw std::logic_error("Factory already initialized"); m_Frame = &frame; }
    void MeshFactory::RequireInitialized() const { if (!m_Frame || ResourceFactory::Get().m_WriteFrame != m_Frame) throw std::logic_error("Factory not initialized or frame not synchronized"); }
    MeshHandle MeshFactory::CreateMesh(const std::string& name, const std::string& group)
    { RequireInitialized(); return MeshHandle(ResourceFactory::Get().CreateMesh(name,group)); }
    void MeshFactory::ReleaseMesh(MeshHandle h) { RequireInitialized(); ResourceFactory::Get().ReleaseTypedResource(h.AsResource(),false); }
    AssetState MeshFactory::GetState(MeshHandle h) const { RequireInitialized(); return ResourceFactory::Get().GetTypedResourceState(h.AsResource(),false); }
}
