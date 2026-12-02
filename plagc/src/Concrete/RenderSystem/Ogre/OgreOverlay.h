#pragma once
#include "Contracts/RenderSystem/OverlayFrame.h"

namespace Ogre
{
    class SceneManager;
    class Camera;
    class ManualObject;
    class TextureGpu;
    class HlmsUnlitDatablock;
    class CompositorWorkspace;
}
namespace plagc
{
    class OgreRendererBackend;
    class OgreOverlay final
    {
    public:
        explicit OgreOverlay(OgreRendererBackend& backend) : m_Backend(backend) {}
        ~OgreOverlay();
        void Update(const OverlayFrame& frame, std::uint64_t workspaceRevision);
        void Hide();
    private:
        void Initialize(const OverlayAtlas& atlas);
        OgreRendererBackend& m_Backend;
        Ogre::SceneManager* m_Scene = nullptr;
        Ogre::Camera* m_Camera = nullptr;
        Ogre::ManualObject* m_Mesh = nullptr;
        Ogre::TextureGpu* m_Texture = nullptr;
        Ogre::HlmsUnlitDatablock* m_Material = nullptr;
        Ogre::CompositorWorkspace* m_Workspace = nullptr;
        std::uint64_t m_WorkspaceRevision = 0;
        bool m_NodeDefined = false, m_WorkspaceDefined = false;
    };
}
