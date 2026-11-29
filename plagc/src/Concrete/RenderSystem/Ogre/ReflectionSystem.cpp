#include "pch.h"
#include "ReflectionSystem.h"
#include "SceneManager.h"
#include "MaterialSystem.h"
#include "Material.h"
#include <OgreHlmsPbsDatablock.h>
#include <OgreParallaxCorrectedCubemap.h>
#include <OgreRoot.h>
#include <OgreSceneManager.h>
#include <OgreParallaxCorrectedCubemapAuto.h>
#include <OgreCubemapProbe.h>
#include <Math/Simple/OgreAabb.h>
#include <OgreMatrix3.h>
#include <OgreId.h>
#include <OgreItem.h>
#include <OgreSubItem.h>
#include <OgrePlanarReflections.h>
#include <OgrePlanarReflectionActor.h>
#include <OgreRenderSystem.h>
#include <OgreRenderSystemCapabilities.h>
#include <Compositor/OgreCompositorNodeDef.h>
#include <Compositor/OgreCompositorWorkspaceDef.h>
#include <Compositor/Pass/PassScene/OgreCompositorPassSceneDef.h>
#include <Compositor/OgreCompositorManager2.h>
#include <OgreResourceGroupManager.h>
#include <OgreScriptCompiler.h>
#include <OgreDataStream.h>
#include "AssetManager/CompositorHandle.h"
#include "PccCaptureScript.h"
namespace plagc
{
    namespace
    {
        Ogre::Vector3 Vec(LightVector3 v) { return Ogre::Vector3(v.X,v.Y,v.Z); }
        Ogre::Quaternion Orientation(const PlanarReflectionSettings& s)
        {
            Ogre::Quaternion q(s.W,s.X,s.Y,s.Z);
            q.normalise();
            return q;
        }
        void ApplyShape(Ogre::CubemapProbe& probe,const ReflectionProbeSettings& s)
        {
            probe.set(Vec(s.Position),Ogre::Aabb(Vec(s.InfluenceCenter),Vec(s.InfluenceHalfSize)),
                Vec(s.InnerRegion),Ogre::Matrix3::IDENTITY,Ogre::Aabb(Vec(s.CaptureCenter),Vec(s.CaptureHalfSize)));
            probe.mEnabled = s.Enabled; probe.mDirty = true;
        }
    }
    OgreReflectionSystem::OgreReflectionSystem(OgreSceneManager& scene) : m_Scene(scene) {}
    OgreReflectionSystem::~OgreReflectionSystem() { m_Planars.clear(); ClearPlanar(); DestroyNative(); }
    void OgreReflectionSystem::ConfigurePlanar(const PlanarCaptureSettings& s)
    {
        ValidatePlanarCapture(s);
        if (m_Planar) throw std::logic_error("Clear planar reflections before reallocating");
        auto& root=Ogre::Root::getSingleton();
        const auto limit=root.getRenderSystem()->getCapabilities()->getMaximumResolution2D();
        if (limit && s.Resolution>limit) throw std::invalid_argument("Planar texture exceeds device limits");
        auto* manager=root.getCompositorManager2();
        const auto capture="plagc.Planar."+std::to_string(NextCompositorIdentity());
        m_PlanarCapture=capture;
        try {
            auto* node=manager->addNodeDefinition(capture+"_Node");
            node->addTextureSourceName("capture",0,Ogre::TextureDefinitionBase::TEXTURE_INPUT);
            node->setNumTargetPass(1);
            auto* target=node->addTargetPass("capture");
            target->setNumPasses(1);
            auto* pass=static_cast<Ogre::CompositorPassSceneDef*>(target->addPass(Ogre::PASS_SCENE));
            pass->setAllLoadActions(Ogre::LoadAction::Clear);
            pass->setAllClearColours(Ogre::ColourValue::Black);
            pass->mIncludeOverlays=false;
            pass->mLastRQ=200;
            pass->mStoreActionDepth=Ogre::StoreAction::DontCare;
            pass->mStoreActionStencil=Ogre::StoreAction::DontCare;
            manager->addWorkspaceDefinition(capture)->connectExternal(0,node->getName(),0);
            auto next=MakeUnique<Ogre::PlanarReflections>(m_Scene.GetOgreSceneManager(),manager,s.MaxDistance,nullptr);
            next->setMaxActiveActors(s.MaxActive,Ogre::IdString(capture),true,s.Resolution,s.Resolution,false,Ogre::PFG_RGBA16_FLOAT,false);
            m_Planar=std::move(next);
        } catch (...) { ClearPlanar(); throw; }
    }
    void OgreReflectionSystem::ClearPlanar()
    {
        if (!m_Planars.empty()) throw std::logic_error("Destroy planar reflections before clearing their allocation");
        while (!m_PlanarReceivers.empty()) BeforeDestroyItem(m_PlanarReceivers.begin()->first);
        if (m_Planar) {
            auto* pbs=m_Scene.GetOgreMaterialSystem()->GetOgrePBS();
            if (pbs->getPlanarReflections()==m_Planar.get()) pbs->setPlanarReflections(nullptr);
            m_Planar.reset();
        }
        if (m_PlanarCapture.empty()) return;
        auto* manager=Ogre::Root::getSingleton().getCompositorManager2();
        if (manager->hasWorkspaceDefinition(m_PlanarCapture)) manager->removeWorkspaceDefinition(m_PlanarCapture);
        const auto node=m_PlanarCapture+"_Node";
        if (manager->hasNodeDefinition(node)) manager->removeNodeDefinition(node);
        m_PlanarCapture.clear();
    }
    PlanarReflection& OgreReflectionSystem::CreatePlanar(ScenePlanarReflectionHandle h,const std::string& name,const PlanarReflectionSettings& s)
    {
        ValidatePlanarReflection(s);
        if (!m_Planar || !h || name.empty() || m_UsedPlanars.contains(h) || m_Planars.size()>=254)
            throw std::invalid_argument("Invalid planar reflection or unconfigured allocation");
        for (const auto& [id,plane]:m_Planars)
            if (plane->GetName()==name) throw std::invalid_argument("Duplicate planar reflection name");
        m_UsedPlanars.insert(h);
        auto plane=MakeUnique<OgrePlanarReflection>();
        plane->m_Name=name;
        auto [it, inserted]=m_Planars.emplace(h,std::move(plane));
        try {
            it->second->m_Actor=m_Planar->addActor(Ogre::PlanarReflectionActor(Vec(s.Center),
                Ogre::Vector2(s.HalfWidth,s.HalfHeight),Orientation(s)));
            it->second->SetSettings(s);
            return *it->second;
        } catch (...) {
            if (it->second->m_Actor) m_Planar->destroyActor(it->second->m_Actor);
            m_Planars.erase(it);
            throw;
        }
    }
    PlanarReflection& OgreReflectionSystem::GetPlanar(ScenePlanarReflectionHandle h)
    {
        auto it=m_Planars.find(h);
        if (it==m_Planars.end()) throw std::invalid_argument("Unknown planar reflection");
        return *it->second;
    }
    void OgreReflectionSystem::DestroyPlanar(ScenePlanarReflectionHandle h)
    {
        auto& plane=static_cast<OgrePlanarReflection&>(GetPlanar(h));
        m_Planar->destroyActor(plane.m_Actor);
        m_Planars.erase(h);
    }
    void OgrePlanarReflection::SetSettings(const PlanarReflectionSettings& s)
    {
        ValidatePlanarReflection(s);
        m_Actor->setPlane(Vec(s.Center),Ogre::Vector2(s.HalfWidth,s.HalfHeight),Orientation(s));
        m_Actor->mActivationPriority=s.Priority;
        m_Settings=s;
    }
    void OgreReflectionSystem::SetPlanarReceiver(SceneItemHandle h,std::uint32_t index,LightVector3 normal,LightVector3 center,bool enabled)
    {
        if (!m_Planar) throw std::logic_error("Configure planar reflections first");
        auto* item=m_Scene.RequireItem(h);
        if (index>=item->getNumSubItems()) throw std::invalid_argument("Planar receiver subitem out of range");
        auto* sub=item->getSubItem(index);
        auto previous=m_PlanarReceivers.find(h);
        const bool bound=previous!=m_PlanarReceivers.end() && previous->second.contains(index);
        if (!enabled) {
            if (!bound) return;
            m_Planar->removeRenderable(sub);
            previous->second.erase(index);
            if (previous->second.empty()) m_PlanarReceivers.erase(previous);
            return;
        }
        if (bound || sub->mCustomParameter != 0) throw std::logic_error("Subitem already has a rendering association");
        if (!item->getParentSceneNode() || !dynamic_cast<Ogre::HlmsPbsDatablock*>(sub->getDatablock()))
            throw std::invalid_argument("Planar receivers require an attached PBS subitem");
        const auto n=Vec(normal), c=Vec(center);
        if (!std::isfinite(n.squaredLength()) || n.squaredLength()<1e-8f ||
            !std::isfinite(c.x) || !std::isfinite(c.y) || !std::isfinite(c.z))
            throw std::invalid_argument("Invalid planar receiver geometry");
        auto& receivers=m_PlanarReceivers[h];
        try {
            receivers.insert(index);
            m_Planar->addRenderable({sub,item,n.normalisedCopy(),c});
        } catch (...) {
            receivers.erase(index);
            if (receivers.empty()) m_PlanarReceivers.erase(h);
            throw;
        }
    }
    void OgreReflectionSystem::BeforeDestroyItem(SceneItemHandle h)
    {
        auto it=m_PlanarReceivers.find(h);
        if (it==m_PlanarReceivers.end()) return;
        auto* item=m_Scene.RequireItem(h);
        for (const auto index:it->second) m_Planar->removeRenderable(item->getSubItem(index));
        m_PlanarReceivers.erase(it);
    }
    void OgreReflectionSystem::Configure(const ReflectionSettings& s)
    {
        ValidateReflectionSettings(s);
        if (m_Native) throw std::logic_error("Clear reflection system before changing its allocation");
        auto forward = m_Scene.GetForwardLighting();
        if (s.Mode == ReflectionMode::Automatic && (forward.Mode != ForwardLightingMode::ForwardClustered || !forward.ProbesPerCell))
            throw std::logic_error("Automatic PCC requires ForwardClustered with probe capacity");
        auto& root = Ogre::Root::getSingleton();
        auto* manager = root.getCompositorManager2();
        if (!s.CaptureWorkspace.empty() && !manager->hasWorkspaceDefinition(Ogre::IdString(s.CaptureWorkspace)))
            throw std::invalid_argument("Missing compatible cubemap-capture workspace definition");
        auto* materials = m_Scene.GetOgreMaterialSystem();
        materials->ClaimReflectionSystem(*this);
        try
        {
            std::string capture = s.CaptureWorkspace;
            if (capture.empty()) {
                capture = "plagc.PCC." + std::to_string(NextCompositorIdentity());
                m_OwnedCapture = capture;
                auto text = detail::BuildPccCaptureScript(capture,s);
                Ogre::DataStreamPtr stream(new Ogre::MemoryDataStream(capture+".compositor",text.data(),text.size(),false,true));
                Ogre::ScriptCompilerManager::getSingleton().parseScript(stream,"General");
                if (!manager->hasWorkspaceDefinition(Ogre::IdString(capture)) ||
                    !manager->hasNodeDefinition(Ogre::IdString(capture+"_Node")))
                    throw std::runtime_error("Generated cubemap capture definition failed to load");
            }
            auto* def = manager->getWorkspaceDefinition(Ogre::IdString(capture));
            Owner<Ogre::ParallaxCorrectedCubemapBase> next;
            if (s.Mode == ReflectionMode::Automatic)
            {
                auto autoPcc = MakeUnique<Ogre::ParallaxCorrectedCubemapAuto>(Ogre::Id::generateNewId<Ogre::ParallaxCorrectedCubemapAuto>(),
                    &root,m_Scene.GetOgreSceneManager(),def);
                autoPcc->setEnabled(true,s.Resolution,s.Resolution,s.MaxProbes,Ogre::PFG_RGBA8_UNORM_SRGB);
                next = std::move(autoPcc);
            }
            else
            {
                auto manual = MakeUnique<Ogre::ParallaxCorrectedCubemap>(Ogre::Id::generateNewId<Ogre::ParallaxCorrectedCubemap>(),
                    &root,m_Scene.GetOgreSceneManager(),def,s.ProxyRenderQueue,s.ProxyVisibilityMask,0u);
                manual->setEnabled(true,s.Resolution,s.Resolution,Ogre::PFG_RGBA8_UNORM_SRGB);
                next = std::move(manual);
            }
            next->mPaused = true;
            m_Settings = s; m_Native = std::move(next);
        }
        catch (...) { materials->ReleaseReflectionSystem(*this); RemoveCaptureDefinition(); throw; }
    }
    void OgreReflectionSystem::Clear()
    {
        if (!m_Probes.empty()) throw std::logic_error("Destroy reflection probes before clearing reflection allocation");
        DestroyNative();
    }
    void OgreReflectionSystem::RemoveCaptureDefinition()
    {
        if (m_OwnedCapture.empty()) return;
        auto* manager=Ogre::Root::getSingleton().getCompositorManager2();
        if (manager->hasWorkspaceDefinition(Ogre::IdString(m_OwnedCapture)))
            manager->removeWorkspaceDefinition(Ogre::IdString(m_OwnedCapture));
        if (manager->hasNodeDefinition(Ogre::IdString(m_OwnedCapture+"_Node")))
            manager->removeNodeDefinition(Ogre::IdString(m_OwnedCapture+"_Node"));
        m_OwnedCapture.clear();
    }
    void OgreReflectionSystem::DestroyNative()
    {
        if (!m_Native) return;
        ApplyAssignments(false); m_Assignments.clear();
        m_Scene.GetOgreMaterialSystem()->ReleaseReflectionSystem(*this);
        m_Native->mPaused = true;
        // Native owner destroys the capture workspaces and probes before scene teardown.
        m_Native->destroyAllProbes(); m_Probes.clear(); m_Native.reset();
        RemoveCaptureDefinition();
    }
    ReflectionProbe& OgreReflectionSystem::CreateProbe(SceneReflectionProbeHandle h,const std::string& name,const ReflectionProbeSettings& s)
    {
        ValidateReflectionProbe(s);
        if (!m_Native || !h || name.empty() || m_UsedHandles.contains(h) || m_Probes.size() >= m_Settings.MaxProbes)
            throw std::invalid_argument("Invalid probe or reflection capacity exceeded");
        for (const auto& [id,p] : m_Probes) if (p->GetName() == name) throw std::invalid_argument("Duplicate probe name");
        m_UsedHandles.insert(h);
        auto wrapper = MakeUnique<OgreReflectionProbe>(); wrapper->m_Name = name; wrapper->m_Settings = s;
        auto [it, inserted] = m_Probes.emplace(h,std::move(wrapper));
        try
        {
            auto* probe = m_Native->createProbe(); it->second->m_Native = probe;
            probe->setTextureParams(m_Settings.Resolution,m_Settings.Resolution,m_Settings.Mode==ReflectionMode::Manual,Ogre::PFG_RGBA8_UNORM_SRGB,s.Static);
            ApplyShape(*probe,s); probe->initWorkspace(s.NearClip,s.FarClip);
            if (!probe->isInitialized()) throw std::runtime_error("PCC probe initialization failed");
            return *it->second;
        }
        catch (...) { if (it->second->m_Native) m_Native->destroyProbe(it->second->m_Native); m_Probes.erase(it); throw; }
    }
    ReflectionProbe& OgreReflectionSystem::GetProbe(SceneReflectionProbeHandle h)
    { auto it = m_Probes.find(h); if (it == m_Probes.end()) throw std::invalid_argument("Unknown reflection probe"); return *it->second; }
    void OgreReflectionSystem::DestroyProbe(SceneReflectionProbeHandle h)
    {
        auto it = m_Probes.find(h); if (it == m_Probes.end()) throw std::invalid_argument("Unknown reflection probe");
        for (auto binding = m_Assignments.begin(); binding != m_Assignments.end(); )
        {
            if (binding->second == h) { DetachAssignment(binding->first,h); binding = m_Assignments.erase(binding); }
            else ++binding;
        }
        m_Native->destroyProbe(it->second->m_Native); m_Probes.erase(it);
    }
    void OgreReflectionSystem::DetachAssignment(MaterialHandle material, SceneReflectionProbeHandle probe)
    {
        auto* wrapper = dynamic_cast<OgrePBSMaterial*>(m_Scene.GetOgreMaterialSystem()->GetMaterial(material));
        auto it = m_Probes.find(probe);
        if (!wrapper || it == m_Probes.end()) return;
        auto* block = static_cast<Ogre::HlmsPbsDatablock*>(wrapper->GetOgreDatablock());
        if (block->getCubemapProbe() == it->second->m_Native) block->setCubemapProbe(nullptr);
    }
    void OgreReflectionSystem::ApplyAssignments(bool active)
    {
        for (auto it=m_Assignments.begin(); it!=m_Assignments.end(); )
        {
            auto* wrapper=dynamic_cast<OgrePBSMaterial*>(m_Scene.GetOgreMaterialSystem()->GetMaterial(it->first));
            auto probe=m_Probes.find(it->second);
            if (!wrapper || probe==m_Probes.end()) { it=m_Assignments.erase(it); continue; }
            auto* block=static_cast<Ogre::HlmsPbsDatablock*>(wrapper->GetOgreDatablock());
            auto* native=probe->second->m_Native;
            if (active && probe->second->GetSettings().Enabled)
            {
                if (block->getCubemapProbe()!=native) block->setCubemapProbe(native);
            }
            else if (block->getCubemapProbe()==native) block->setCubemapProbe(nullptr);
            ++it;
        }
    }
    void OgreReflectionSystem::AssignMaterialProbe(PBSMaterialHandle material, SceneReflectionProbeHandle probe)
    {
        if (!m_Native || m_Settings.Mode!=ReflectionMode::Manual || !material)
            throw std::logic_error("Manual reflection system and valid PBS material required");
        GetProbe(probe);
        if (!dynamic_cast<OgrePBSMaterial*>(m_Scene.GetOgreMaterialSystem()->GetMaterial(material.AsMaterial())))
            throw std::invalid_argument("Invalid PBS material handle");
        auto old=m_Assignments.find(material.AsMaterial());
        if (old!=m_Assignments.end() && old->second!=probe) DetachAssignment(old->first,old->second);
        m_Assignments.insert_or_assign(material.AsMaterial(),probe);
        // Bind only from PrepareFrame once the owning scene is selected.
    }
    void OgreReflectionSystem::ClearMaterialProbe(PBSMaterialHandle material)
    {
        auto it=m_Assignments.find(material.AsMaterial());
        if (it==m_Assignments.end()) throw std::invalid_argument("Material has no manual reflection assignment");
        DetachAssignment(it->first,it->second); m_Assignments.erase(it);
    }
    void OgreReflectionSystem::BindForScene(OgreSceneManager* scene)
    {
        const bool active=scene==&m_Scene && m_Native;
        ApplyAssignments(active);
        m_Scene.GetOgreMaterialSystem()->BindReflectionSystem(active ? m_Native.get() : nullptr);
    }
    void OgreReflectionSystem::PrepareFrame(OgreSceneManager* scene,Ogre::Camera* camera)
    {
        if (!m_Native) return;
        const bool active = scene == &m_Scene && camera;
        m_Native->mPaused = !active;
        if (!active) ApplyAssignments(false);
        m_Scene.GetOgreMaterialSystem()->BindReflectionSystem(active ? m_Native.get() : nullptr);
        if (active)
        {
            if (m_Settings.Mode == ReflectionMode::Automatic)
                static_cast<Ogre::ParallaxCorrectedCubemapAuto*>(m_Native.get())->setUpdatedTrackedDataFromCamera(camera);
            else
            {
                static_cast<Ogre::ParallaxCorrectedCubemap*>(m_Native.get())->setUpdatedTrackedDataFromCamera(camera);
                ApplyAssignments(true);
            }
        }
    }
    void OgreReflectionProbe::SetSettings(const ReflectionProbeSettings& s)
    {
        ValidateReflectionProbe(s);
        if (s.NearClip != m_Settings.NearClip || s.FarClip != m_Settings.FarClip)
            throw std::invalid_argument("Recreate probe to change capture clipping in this increment");
        if (s.Static != m_Settings.Static) m_Native->setStatic(s.Static);
        ApplyShape(*m_Native,s); m_Settings = s;
    }
    void OgreReflectionProbe::SetEnabled(bool enabled)
    { m_Native->mEnabled = enabled; m_Settings.Enabled = enabled; if (enabled) m_Native->mDirty = true; }
    void OgreReflectionProbe::RequestUpdate() { m_Native->mDirty = true; }
}
