#pragma once
#include "ResourceHandle.h"
#include "AssetState.h"
namespace plagc
{
    class RenderFrame;
    class MeshFactory final
    {
    public:
        static MeshFactory& Get();
        MeshFactory(const MeshFactory&) = delete;
        MeshFactory& operator=(const MeshFactory&) = delete;
        void Initialize(RenderFrame& frame);
        void Shutdown() noexcept { m_Frame = nullptr; }
        void SetWriteFrame(RenderFrame& frame) { m_Frame = &frame; }
        MeshHandle CreateMesh(const std::string& name, const std::string& group = "General");
        void ReleaseMesh(MeshHandle handle);
        AssetState GetState(MeshHandle handle) const;
    private:
        MeshFactory() = default;
        void RequireInitialized() const;
        RenderFrame* m_Frame = nullptr;
    };
}
