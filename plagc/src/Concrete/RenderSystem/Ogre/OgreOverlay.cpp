#include "pch.h"
#include "OgreOverlay.h"
#include "RendererBackend.h"
#include <Ogre.h>
#include <OgreWindow.h>
#include <OgreManualObject2.h>
#include <OgreImage2.h>
#include <OgreTextureGpuManager.h>
#include <OgreHlmsUnlitDatablock.h>
#include <OgreHlmsManager.h>
#include <OgreHlms.h>
#include <Compositor/OgreCompositorManager2.h>
#include <Compositor/OgreCompositorNodeDef.h>
#include <Compositor/OgreCompositorWorkspace.h>
#include <Compositor/OgreCompositorWorkspaceDef.h>
#include <Compositor/Pass/PassScene/OgreCompositorPassSceneDef.h>
#include <algorithm>
#include <array>
#include <cmath>

namespace plagc
{
    namespace
    {
        constexpr char Workspace[] = "plagc.EditorOverlay.Workspace";
        constexpr char Node[] = "plagc.EditorOverlay.Node";
        constexpr char Material[] = "plagc.EditorOverlay.Material";

        OverlayVertex Interpolate(const OverlayVertex& a, const OverlayVertex& b, float t)
        {
            OverlayVertex v{std::lerp(a.x,b.x,t), std::lerp(a.y,b.y,t),
                            std::lerp(a.u,b.u,t), std::lerp(a.v,b.v,t), {}};
            for (size_t i=0; i<4; ++i) v.colour[i]=std::lerp(a.colour[i],b.colour[i],t);
            return v;
        }

        // Clip one triangle in logical window coordinates, preserving UV and colour.
        using Polygon = std::array<OverlayVertex, 8>;
        int Clip(Polygon& polygon, const std::array<float,4>& rect)
        {
            int count=3;
            for (int edge=0; edge<4 && count; ++edge)
            {
                const auto distance = [&](const OverlayVertex& v) {
                    const float value = (edge % 2) ? v.y : v.x;
                    return edge < 2 ? value-rect[edge] : rect[edge]-value;
                };
                Polygon next;
                int size=0;
                auto previous=polygon[count-1];
                float dp=distance(previous);
                for (int i=0; i<count; ++i)
                {
                    const auto current=polygon[i];
                    const float dc=distance(current);
                    if ((dp<0 && dc>0) || (dp>0 && dc<0))
                        next[size++]=Interpolate(previous,current,dp/(dp-dc));
                    if (dc>=0) next[size++]=current;
                    previous=current;
                    dp=dc;
                }
                std::copy_n(next.begin(),size,polygon.begin());
                count=size;
            }
            return count;
        }
    }

    void OgreOverlay::Initialize(const OverlayAtlas& atlas)
    {
        auto& root=m_Backend.GetOgreRoot();
        auto* textures=root.getRenderSystem()->getTextureGpuManager();
        m_Texture=textures->createTexture("plagc.EditorOverlay.Font",Ogre::GpuPageOutStrategy::Discard,
            Ogre::TextureFlags::ManualTexture,Ogre::TextureTypes::Type2D);
        m_Texture->setResolution(atlas.width,atlas.height);
        m_Texture->setPixelFormat(Ogre::PFG_RGBA8_UNORM);
        m_Texture->setNumMipmaps(1);
        m_Texture->scheduleTransitionTo(Ogre::GpuResidency::Resident);
        Ogre::Image2 image;
        image.loadDynamicImage(const_cast<unsigned char*>(atlas.rgba.data()),atlas.width,atlas.height,1,
            Ogre::TextureTypes::Type2D,Ogre::PFG_RGBA8_UNORM,false);
        image.uploadTo(m_Texture,0,0);
        Ogre::HlmsMacroblock raster;
        raster.mDepthCheck=false;
        raster.mDepthWrite=false;
        raster.mCullMode=Ogre::CULL_NONE;
        Ogre::HlmsBlendblock blend;
        blend.setBlendType(Ogre::SBT_TRANSPARENT_ALPHA);
        auto* unlit=root.getHlmsManager()->getHlms(Ogre::HLMS_UNLIT);
        m_Material=static_cast<Ogre::HlmsUnlitDatablock*>(
            unlit->createDatablock(Material,Material,raster,blend,Ogre::HlmsParamVec()));
        static_cast<Ogre::HlmsUnlitBaseTextureDatablock&>(*m_Material).setTexture(0,m_Texture);

        m_Scene=root.createSceneManager(Ogre::ST_GENERIC,1,"plagc.EditorOverlay.Scene");
        m_Camera=m_Scene->createCamera("plagc.EditorOverlay.Camera");
        m_Camera->setProjectionType(Ogre::PT_ORTHOGRAPHIC);
        m_Camera->setAutoAspectRatio(false);
        m_Camera->setNearClipDistance(0.1f);
        m_Camera->setFarClipDistance(10);
        m_Mesh=m_Scene->createManualObject();
        m_Scene->getRootSceneNode()->createChildSceneNode()->attachObject(m_Mesh);
        auto* compositor=root.getCompositorManager2();
        auto* node=compositor->addNodeDefinition(Node);
        m_NodeDefined=true;
        node->addTextureSourceName("window",0,Ogre::TextureDefinitionBase::TEXTURE_INPUT);
        node->setNumTargetPass(1);
        auto* target=node->addTargetPass("window");
        target->setNumPasses(1);
        auto* pass=target->addPass(Ogre::PASS_SCENE);
        pass->mLoadActionColour[0]=Ogre::LoadAction::Load;
        pass->mLoadActionDepth=pass->mLoadActionStencil=Ogre::LoadAction::DontCare;
        pass->mStoreActionDepth=pass->mStoreActionStencil=Ogre::StoreAction::DontCare;
        auto* def=compositor->addWorkspaceDefinition(Workspace);
        m_WorkspaceDefined=true;
        def->connectExternal(0,node->getName(),0);

    }

    void OgreOverlay::Hide()
    {
        if (m_Workspace) m_Workspace->setEnabled(false);
    }

    void OgreOverlay::Update(const OverlayFrame& frame, std::uint64_t workspaceRevision)
    {
        if (frame.width<=0 || frame.height<=0 || frame.draws.empty()) { Hide(); return; }
        if (!m_Scene) Initialize(*frame.atlas);
        if (!m_Workspace || m_WorkspaceRevision != workspaceRevision)
        {
            auto* compositor = m_Backend.GetOgreRoot().getCompositorManager2();
            auto* next = compositor->addWorkspace(m_Scene, m_Backend.GetOgreWindow().getTexture(),
                                                  m_Camera, Workspace, true, -1);
            if (m_Workspace) compositor->removeWorkspace(m_Workspace);
            m_Workspace = next;
            m_WorkspaceRevision = workspaceRevision;
        }
        m_Workspace->setEnabled(true);
        m_Camera->setOrthoWindow(frame.width,frame.height);
        m_Mesh->clear();
        std::uint32_t vertexCount=0;
        for (const auto& draw : frame.draws)
        {
            if (draw.texture!=OverlayFrame::FontTexture) continue;
            for (unsigned i=0; i+2<draw.count; i+=3)
            {
                Polygon polygon;
                for (unsigned j=0; j<3; ++j)
                    polygon[j]=frame.vertices[frame.indices[draw.firstIndex+i+j]];
                const int size=Clip(polygon,draw.clip);
                if (size<3) continue;
                if (!vertexCount) m_Mesh->begin(Material);
                for (int j=0; j<size; ++j)
                {
                    const auto& v=polygon[j];
                    m_Mesh->position(v.x-frame.width*0.5f,frame.height*0.5f-v.y,-1);
                    m_Mesh->textureCoord(v.u,v.v);
                    m_Mesh->colour(v.colour[0],v.colour[1],v.colour[2],v.colour[3]);
                }
                for (int j=1; j+1<size; ++j)
                    m_Mesh->triangle(vertexCount,vertexCount+j,vertexCount+j+1);
                vertexCount+=size;
            }
        }
        if (vertexCount) m_Mesh->end();
    }

    OgreOverlay::~OgreOverlay()
    {
        auto& root=m_Backend.GetOgreRoot();
        auto* compositor=root.getCompositorManager2();
        if (m_Workspace) compositor->removeWorkspace(m_Workspace);
        if (m_WorkspaceDefined) compositor->removeWorkspaceDefinition(Workspace);
        if (m_NodeDefined) compositor->removeNodeDefinition(Node);
        if (m_Scene) root.destroySceneManager(m_Scene);
        if (m_Material) root.getHlmsManager()->getHlms(Ogre::HLMS_UNLIT)->destroyDatablock(Material);
        if (m_Texture) root.getRenderSystem()->getTextureGpuManager()->destroyTexture(m_Texture);
    }
}
