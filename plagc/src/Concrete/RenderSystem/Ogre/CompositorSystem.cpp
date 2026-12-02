#include "pch.h"
#include "CompositorSystem.h"
#include "HDRCompositorScript.h"
#include "RendererBackend.h"
#include "SceneManager.h"
#include "Camera.h"
#include "MaterialSystem.h"
#include "Texture.h"
#include "ReflectionSystem.h"
#include "GlobalIlluminationSystem.h"
#include <OgrePlanarReflections.h>
#include "Contracts/RenderSystem/ResourceManager.h"
#include <Ogre.h>
#include <OgreWindow.h>
#include <OgreTextureGpu.h>
#include <Compositor/OgreCompositorManager2.h>
#include <Compositor/OgreCompositorWorkspace.h>
#include <Compositor/OgreCompositorShadowNode.h>
#include <Compositor/OgreCompositorShadowNodeDef.h>
#include <Compositor/OgreCompositorNodeDef.h>
#include <Compositor/OgreCompositorNode.h>
#include <Compositor/Pass/PassQuad/OgreCompositorPassQuad.h>
#include <Compositor/Pass/PassQuad/OgreCompositorPassQuadDef.h>
#include <OgreResourceGroupManager.h>
#include <OgreScriptCompiler.h>
#include <OgreDataStream.h>
#include <algorithm>
#include <OgrePass.h>
#include <OgreMaterialManager.h>
#include <OgreSubItem.h>
#include <OgreItem.h>
#include <OgreHlmsPbsDatablock.h>
#include <OgreHlmsUnlitDatablock.h>
#include <Compositor/OgreCompositorWorkspaceDef.h>
#include <Compositor/Pass/PassScene/OgreCompositorPassScene.h>
#include <OgreTextureUnitState.h>
#include <OgreTextureGpuManager.h>
#include <OgreGpuProgramParams.h>
#include <Compositor/Pass/PassScene/OgreCompositorPassSceneDef.h>
#include <stdexcept>
#include <cmath>
#include <vector>
#include <array>
#include <sstream>
#include <locale>
#include <OgreRenderSystemCapabilities.h>
namespace plagc
{
    using detail::ConfigureHDRPasses;
    using detail::ConfigurePBSPasses;
    using detail::HDRPasses;
    using detail::UsesCinematicPass;
    using detail::UsesPBSPrepass;
    namespace {
        bool IsFullViewport(ViewportSettings v)
        { return v.Left == 0 && v.Top == 0 && v.Width == 1 && v.Height == 1; }
        bool ViewportsOverlap(ViewportSettings a, ViewportSettings b)
        {
            return a.Left < b.Left + b.Width && b.Left < a.Left + a.Width &&
                a.Top < b.Top + b.Height && b.Top < a.Top + a.Height;
        }
        OgreTexture* RequireColorLUT(const CinematicSettings& settings) {
            if (!settings.ColorLUT) return nullptr;
            auto* tex=dynamic_cast<OgreTexture*>(ResourceManager::Get().GetTexture(settings.ColorLUT.AsResource()));
            if (!tex) throw std::invalid_argument("Unknown color LUT texture");
            ValidateColorLUTMetadata(tex->GetMetadata(),settings.LUTSize);
            return tex;
        }
        struct LUTReference {
            ResourceHandle Handle;
            explicit LUTReference(ResourceHandle h):Handle(h) { ResourceManager::Get().RetainTexture(h); }
            ~LUTReference() { ResourceManager::Get().ReleaseTextureReference(Handle); }
        };
        std::shared_ptr<void> PinColorLUT(const CinematicSettings& settings) {
            if (!RequireColorLUT(settings)) return {};
            return std::make_shared<LUTReference>(settings.ColorLUT.AsResource());
        }
    }
    bool OgreWorkspace::IsEnabled() const { return Native->getEnabled(); }
    bool OgreWorkspace::IsValid() const { return Native->isValid(); }
    OgreCompositorSystem::OgreCompositorSystem(OgreRendererBackend& backend)
        : m_Backend(backend), m_Compositor(backend.GetOgreRoot().getCompositorManager2())
    { if (!m_Compositor) throw std::runtime_error("Compositor manager unavailable"); }
    OgreCompositorSystem::~OgreCompositorSystem() { Clear(); }

    OgrePipelineDefinition& OgreCompositorSystem::RequirePipeline(PipelineHandle handle) const
    {
        auto it = m_Pipelines.find(handle.Value);
        if (it == m_Pipelines.end()) throw std::invalid_argument("Unknown pipeline handle");
        return *it->second;
    }
    OgreWorkspace& OgreCompositorSystem::RequireWorkspace(WorkspaceHandle handle) const
    {
        auto it = m_Workspaces.find(handle.Value);
        if (it == m_Workspaces.end()) throw std::invalid_argument("Unknown workspace handle");
        return *it->second;
    }
    const PipelineDefinition& OgreCompositorSystem::GetPipeline(PipelineHandle h) const { return RequirePipeline(h); }
    const Workspace& OgreCompositorSystem::GetWorkspace(WorkspaceHandle h) const { return RequireWorkspace(h); }
    void OgreCompositorSystem::RemoveDefinition(const OgrePipelineDefinition& p)
    {
        if (!p.OwnsDefinition) return;
        if (m_Compositor->hasWorkspaceDefinition(Ogre::IdString(p.NativeName))) m_Compositor->removeWorkspaceDefinition(Ogre::IdString(p.NativeName));
        if (m_Compositor->hasNodeDefinition(Ogre::IdString(p.NativeName + "_Node"))) m_Compositor->removeNodeDefinition(Ogre::IdString(p.NativeName + "_Node"));
        if (!p.CinematicMaterial.empty()) Ogre::MaterialManager::getSingleton().remove(p.CinematicMaterial);
        if (!p.ShadowName.empty() && m_Compositor->hasShadowNodeDefinition(Ogre::IdString(p.ShadowName))) m_Compositor->removeShadowNodeDefinition(Ogre::IdString(p.ShadowName));
    }
    Owner<OgrePipelineDefinition> OgreCompositorSystem::BuildDefinition(const std::string& name, const PipelineConfig& config, bool privateHDR)
    {
        ValidatePipelineConfig(config);
        auto p = MakeUnique<OgrePipelineDefinition>();
        p->Name = name; p->Config = config;
        if (config.HDR) p->LUTReference=PinColorLUT(config.HDR->Cinematic);
        if (!config.ScriptWorkspace.empty()) {
            if (!m_Compositor->hasWorkspaceDefinition(Ogre::IdString(config.ScriptWorkspace)))
                throw std::invalid_argument("Preloaded compositor workspace not found");
            p->OwnsDefinition = false;
            p->NativeName = config.ScriptWorkspace;
            return p;
        }
        p->NativeName = "plagc.Pipeline." + std::to_string(NextCompositorIdentity());
        if (config.Settings.Shadows) p->ShadowName = p->NativeName + ".Shadow";
        try
        {
            if (config.Settings.Shadows) BuildShadowNode(p->ShadowName, *config.Settings.Shadows);
            if (config.HDR) {
                auto& groups = Ogre::ResourceGroupManager::getSingleton();
                if (!groups.resourceGroupExists("PLAGC_HDR"))
                    throw std::runtime_error("Register rendering_media/HDR in resource group PLAGC_HDR first");
                if (!groups.isResourceGroupInitialised("PLAGC_HDR")) groups.initialiseResourceGroup("PLAGC_HDR", false);
                auto source = groups.openResource("PLAGC_HDR.compositor", "PLAGC_HDR");
                std::string script = source->getAsString();
                const auto replaceAll = [&](const std::string& from,const std::string& to) {
                    size_t pos=0; unsigned count=0;
                    while ((pos=script.find(from,pos))!=std::string::npos) {
                        script.replace(pos,from.size(),to); pos+=to.size(); ++count;
                    }
                    if (!count) throw std::runtime_error("Incompatible HDR compositor template: "+from);
                };
                replaceAll("plagc.HDR.Node",p->NativeName+"_Node");
                replaceAll("plagc.HDR.Workspace",p->NativeName);
                replaceAll("shadows off",p->ShadowName.empty()?"shadows off":"shadows "+p->ShadowName+" first");
                if (config.MSAASamples > 1) {
                    const auto* caps = Ogre::Root::getSingleton().getRenderSystem()->getCapabilities();
                    if (!caps->hasCapability(Ogre::RSC_EXPLICIT_FSAA_RESOLVE))
                        throw std::runtime_error("Explicit multisample surfaces unavailable");
                    const auto count = std::to_string(config.MSAASamples);
                    replaceAll("texture hdrDepth target_width target_height PFG_D32_FLOAT msaa 1",
                        "texture hdrDepth target_width target_height PFG_R32_FLOAT depth_pool 0 msaa 1\n"
                        "    texture hdrMSColor target_width target_height PFG_RGBA16_FLOAT msaa "+count+" explicit_resolve not_texture\n"
                        "    texture hdrMSDepth target_width target_height PFG_D32_FLOAT msaa "+count+" explicit_resolve");
                    replaceAll("rtv hdrColor\n    {\n        depth hdrDepth\n    }",
                        "rtv hdrSceneMS\n    {\n        colour 0 hdrMSColor resolve hdrColor\n        depth hdrMSDepth\n    }");
                    replaceAll("target hdrColor\n    {\n        pass render_scene", "target hdrSceneMS\n    {\n        pass render_scene");
                    replaceAll("colour store\n                depth store", "colour resolve\n                depth store");
                    replaceAll("    target aoFactor\n", R"MSAA(    target hdrDepth
    {
        pass render_quad
        {
            identifier 8112
            load
            {
                all dont_care
            }
            store
            {
                all dont_care
                colour store
            }
            material plagc/HDR/ResolveDepth
            input 0 hdrMSDepth
        }
    }
    target aoFactor
)MSAA");
                }
                if (config.RenderScale != 1.f || config.AOResolutionScale != 0.5f) {
                    const auto dimensions=[](float scale) {
                        std::ostringstream text;
                        text.imbue(std::locale::classic());
                        text.precision(9);
                        text << scale;
                        return "target_width_scaled "+text.str()+" target_height_scaled "+text.str();
                    };
                    // Use a temporary unique marker so AO is not rewritten by the bloom scaling step.
                    replaceAll("texture aoFactor target_width_scaled 0.5 target_height_scaled 0.5", "texture aoFactor PLAGC_AO_DIMENSIONS");
                    replaceAll("target_width_scaled 0.5 target_height_scaled 0.5",dimensions(config.RenderScale*0.5f));
                    replaceAll("PLAGC_AO_DIMENSIONS",dimensions(config.RenderScale*config.AOResolutionScale));
                    replaceAll("target_width target_height",dimensions(config.RenderScale));
                }
                if (UsesPBSPrepass(config) &&
                    Ogre::Root::getSingleton().getRenderSystem()->getCapabilities()->getNumMultiRenderTargets()<2)
                    throw std::runtime_error("PBS prepass requires two simultaneous color targets");
                if (UsesPBSPrepass(config) || config.Refraction) ConfigurePBSPasses(script,config,p->ShadowName);
                std::string smaaPasses;
                if (config.HDR->AntiAliasing.Mode==AntiAliasingMode::SMAA)
                    smaaPasses=groups.openResource("PLAGC_SMAA.passes","PLAGC_HDR")->getAsString();
                ConfigureHDRPasses(script,*config.HDR,smaaPasses);
                if (privateHDR && UsesCinematicPass(config.HDR->Cinematic)) {
                    auto sourceMaterial = Ogre::MaterialManager::getSingleton().getByName("plagc/HDR/Cinematic");
                    if (!sourceMaterial) throw std::runtime_error("Missing HDR cinematic material");
                    auto clone = sourceMaterial->clone(p->NativeName + ".Cinematic");
                    p->CinematicMaterial = clone->getName();
                    replaceAll("material plagc/HDR/Cinematic","material "+p->CinematicMaterial);
                }
                Ogre::DataStreamPtr stream(new Ogre::MemoryDataStream(p->NativeName+".compositor",script.data(),script.size(),false,true));
                Ogre::ScriptCompilerManager::getSingleton().parseScript(stream,"PLAGC_HDR");
                if (!m_Compositor->hasWorkspaceDefinition(Ogre::IdString(p->NativeName)) ||
                    !m_Compositor->hasNodeDefinition(Ogre::IdString(p->NativeName+"_Node")))
                    throw std::runtime_error("Built-in HDR compositor definition failed to load");
            } else {
                auto* basic = m_Compositor->addNodeDefinition(p->NativeName + "_Node");
                basic->addTextureSourceName("outputTarget",0,Ogre::TextureDefinitionBase::TEXTURE_INPUT);
                basic->setNumTargetPass(1);
                auto* target = basic->addTargetPass("outputTarget");
                target->setNumPasses(1);
                auto* scene = static_cast<Ogre::CompositorPassSceneDef*>(target->addPass(Ogre::PASS_SCENE));
                scene->setAllClearColours(Ogre::ColourValue(config.ClearR,config.ClearG,config.ClearB,config.ClearA));
                scene->setAllLoadActions(Ogre::LoadAction::Clear);
                scene->mStoreActionDepth = Ogre::StoreAction::DontCare;
                scene->mStoreActionStencil = Ogre::StoreAction::DontCare;
                if (!p->ShadowName.empty()) scene->mShadowNode = Ogre::IdString(p->ShadowName);
                m_Compositor->addWorkspaceDefinition(p->NativeName)->connectExternal(0,basic->getName(),0);
            }
            // This definition has no instances yet. Never mutate a live shared definition.
            auto* node = m_Compositor->getNodeDefinitionNonConst(Ogre::IdString(p->NativeName + "_Node"));
            bool found = false;
            for (size_t i=0; i<node->getNumTargetPasses(); ++i) {
                for (auto* pass : node->getTargetPass(i)->getCompositorPassesNonConst()) {
                    if (config.HDR && pass->mIdentifier != 8111) pass->mViewportModifierMask = 0;
                    if (pass->mIdentifier==8114 && pass->getType()==Ogre::PASS_QUAD)
                        static_cast<Ogre::CompositorPassQuadDef*>(pass)->mAnalyzeAllTextureLayouts=true;
                    if (pass->getType()!=Ogre::PASS_SCENE) continue;
                    found = true;
                    auto* scene = static_cast<Ogre::CompositorPassSceneDef*>(pass);
                    if (config.HDR) {
                        scene->mClearColour[0] = Ogre::ColourValue(config.ClearR,config.ClearG,config.ClearB,config.ClearA);
                        if (scene->mShadowNode != (p->ShadowName.empty() ? Ogre::IdString() : Ogre::IdString(p->ShadowName)))
                            throw std::runtime_error("HDR shadow node binding failed");
                    }
                    const auto& s = config.ScenePass;
                    if (s.VisibilityMask) scene->setVisibilityMask(*s.VisibilityMask);
                    if (s.LightVisibilityMask) scene->setLightVisibilityMask(*s.LightVisibilityMask);
                    if (s.FirstRenderQueue) scene->mFirstRQ = *s.FirstRenderQueue;
                    if (s.LastRenderQueue) scene->mLastRQ = *s.LastRenderQueue;
                    if (s.EnableForwardPlus) scene->mEnableForwardPlus = *s.EnableForwardPlus;
                    if (s.IncludeOverlays) scene->mIncludeOverlays = *s.IncludeOverlays;
                    if (pass->mIdentifier==8120 || pass->mIdentifier==8121 ||
                        (config.Refraction && pass->mIdentifier!=8122)) scene->mIncludeOverlays=false;
                    if (config.Refraction) {
                        if (pass->mIdentifier==8122) scene->mFirstRQ=200;
                        else scene->mLastRQ=200;
                    }
                    if (s.LodBias) scene->mLodBias = *s.LodBias;
                    if (scene->mFirstRQ >= scene->mLastRQ) throw std::invalid_argument("Invalid native render queue range");
                }
            }
            if (!found) throw std::runtime_error("Generated workspace has no scene pass");
        }
        catch (...) { RemoveDefinition(*p); throw; }
        return p;
    }
    void OgreCompositorSystem::CreatePipeline(PipelineHandle h, const std::string& name, const PipelineConfig& config)
    {
        if (!h || name.empty() || m_UsedPipelineHandles.contains(h.Value)) throw std::invalid_argument("Invalid or duplicate pipeline");
        for (const auto& [id,p] : m_Pipelines) if (p->Name == name) throw std::invalid_argument("Duplicate pipeline name");
        m_UsedPipelineHandles.insert(h.Value);
        auto [it, inserted] = m_Pipelines.try_emplace(h.Value);
        try { it->second = BuildDefinition(name,config); }
        catch (...) { m_Pipelines.erase(it); throw; }
    }
    void OgreCompositorSystem::UpdatePipeline(PipelineHandle h, const PipelineConfig& config)
    {
        auto& old = RequirePipeline(h);
        // Prepare every dependent instance and private override before committing any.
        struct Replacement {
            OgreWorkspace* Workspace = nullptr;
            Ogre::CompositorWorkspace* Native = nullptr;
            bool Enabled = false;
            Owner<OgrePipelineDefinition> Variant;
        };
        std::vector<Replacement> replacements;
        replacements.reserve(m_Workspaces.size());
        auto next = BuildDefinition(old.Name,config);
        try {
            for (const auto& [id,w] : m_Workspaces) {
                if (w->Pipeline != h) continue;
                if (w->SettingsOverride && !next->OwnsDefinition)
                    throw std::logic_error("Reset workspace overrides before selecting a scripted pipeline");
                replacements.push_back({w.get(),nullptr,w->IsEnabled(),{}});
                auto& r = replacements.back();
                if (w->SettingsOverride || config.HDR) {
                    auto applied = w->SettingsOverride ? MergeWorkspaceSettings(config,*w->SettingsOverride) : config;
                    if (applied.HDR && w->HDROverride) applied.HDR = w->HDROverride;
                    r.Variant = BuildDefinition(old.Name,applied,true);
                }
                const auto& definition = r.Variant ? *r.Variant : *next;
                r.Native = Instantiate(definition,*w->Scene,w->Camera,w->Target,w->Viewport,w->ExtraOutputs);
                RestoreStaticShadows(*w,definition,*r.Native);
            }
            const auto prospective = [&](const OgreWorkspace& workspace) -> const OgrePipelineDefinition& {
                for (const auto& r : replacements) if (r.Workspace == &workspace)
                    return r.Variant ? *r.Variant : *next;
                return EffectiveDefinition(workspace);
            };
            for (const auto& r : replacements) if (r.Enabled) {
                ValidateOutput(prospective(*r.Workspace),*r.Workspace->Scene,r.Workspace->Camera,
                    r.Workspace->Target,r.Workspace->Viewport,WorkspaceHandle{r.Workspace->Identity});
                for (const auto& [id,other] : m_Workspaces)
                    if (other.get()!=r.Workspace && other->IsEnabled())
                        ValidateCompatibility(prospective(*r.Workspace),prospective(*other));
            }
            for (const auto& r : replacements) if (r.Enabled)
                ApplySharedState(prospective(*r.Workspace),*r.Workspace->Scene);
        } catch (...) {
            for (auto& r : replacements) {
                if (r.Native) m_Compositor->removeWorkspace(r.Native);
                if (r.Variant) RemoveDefinition(*r.Variant);
            }
            RemoveDefinition(*next);
            throw;
        }
        for (auto& r : replacements) {
            auto& w=*r.Workspace;
            m_Compositor->removeWorkspace(w.Native);
            if (w.Variant) RemoveDefinition(*w.Variant);
            w.Variant=std::move(r.Variant); w.Native=r.Native;
            w.LastHDRFrame={}; w.PreviousViewProjection.reset(); w.PreviousProjection.reset();
            if (!next->Config.HDR) { w.HDROverride.reset(); }
            r.Native->setEnabled(r.Enabled);
        }
        m_OrderDirty = true;
        RemoveDefinition(old);
        m_Pipelines.at(h.Value)=std::move(next);
    }
    void OgreCompositorSystem::DestroyPipeline(PipelineHandle h)
    {
        auto& p = RequirePipeline(h);
        for (const auto& [id,w] : m_Workspaces) if (w->Pipeline == h) throw std::logic_error("Pipeline is in use");
        RemoveDefinition(p); m_Pipelines.erase(h.Value);
    }
    Ogre::CompositorWorkspace* OgreCompositorSystem::Instantiate(const OgrePipelineDefinition& p, OgreSceneManager& scene, Ogre::Camera* camera, TextureHandle target, ViewportSettings viewport,
        const std::vector<TextureHandle>& extra, std::optional<int> position)
    {
        ValidateViewport(viewport);
        if (!p.OwnsDefinition && !IsFullViewport(viewport))
            throw std::invalid_argument("Scripted workspaces require a full viewport");
        if (!camera || camera->getSceneManager() != scene.GetOgreSceneManager()) throw std::invalid_argument("Camera belongs to a different scene");
        auto* output=m_Backend.GetOgreWindow().getTexture();
        if (target) {
            auto* tex=dynamic_cast<OgreTexture*>(ResourceManager::Get().GetTexture(target.AsResource()));
            if (!tex || !tex->GetMetadata().RenderTarget) throw std::invalid_argument("Expected live render texture");
            output=tex->GetOgreTexture();
        }
        if (p.Config.HDR) {
            const auto limit=Ogre::Root::getSingleton().getRenderSystem()->getCapabilities()->getMaximumResolution2D();
            const double scale=p.Config.RenderScale;
            if (!output || !output->getWidth() || !output->getHeight() ||
                (limit && (std::ceil(output->getWidth()*scale)>limit || std::ceil(output->getHeight()*scale)>limit)) ||
                output->getWidth()*scale*std::min({0.5f,p.Config.AOResolutionScale,p.Config.SSRResolutionScale})<1.0 ||
                output->getHeight()*scale*std::min({0.5f,p.Config.AOResolutionScale,p.Config.SSRResolutionScale})<1.0)
                throw std::invalid_argument("Scaled HDR dimensions exceed supported range");
        }
        Ogre::CompositorChannelVec channels;
        channels.push_back(output);
        if (!extra.empty() && p.OwnsDefinition)
            throw std::invalid_argument("Additional output channels require a workspace script");
        for (auto rt:extra) {
            auto* texture=dynamic_cast<OgreTexture*>(ResourceManager::Get().GetTexture(rt.AsResource()));
            if (!texture || !texture->GetMetadata().RenderTarget || rt==target ||
                std::find(channels.begin(),channels.end(),texture->GetOgreTexture())!=channels.end())
                throw std::invalid_argument("Duplicate or invalid external workspace output");
            channels.push_back(texture->GetOgreTexture());
        }
        if (!target) ++m_WindowWorkspaceRevision;
        auto* w = m_Compositor->addWorkspace(scene.GetOgreSceneManager(),channels,camera,p.NativeName,false,
            position.value_or(target?0:-1));
        if (!w || !w->isValid()) { if (w) m_Compositor->removeWorkspace(w); throw std::runtime_error("Invalid native workspace"); }
        try {
            if (p.Config.HDR) {
                if (p.Config.MSAASamples>1) {
                    auto* node=w->findNode(Ogre::IdString(p.NativeName+"_Node"));
                    if (!node) throw std::runtime_error("Missing multisample HDR node");
                    for (const char* name : {"hdrMSColor","hdrMSDepth"}) {
                        auto* tex=node->getDefinedTexture(Ogre::IdString(name));
                        if (!tex || tex->getSampleDescription().getColourSamples()!=p.Config.MSAASamples)
                            throw std::runtime_error("Requested HDR sample count unsupported");
                    }
                    bool resolve=false;
                    for (auto* pass : node->_getPasses()) {
                        if (pass->getDefinition()->mIdentifier != 8112) continue;
                        auto* quad=dynamic_cast<Ogre::CompositorPassQuad*>(pass);
                        if (resolve || !quad || !quad->getPass() || !quad->getPass()->hasFragmentProgram())
                            throw std::runtime_error("Invalid multisample depth resolve pass");
                        resolve=true;
                    }
                    if (!resolve) throw std::runtime_error("Missing multisample depth resolve pass");
                }
                ApplyHDRParameters(*w,p.NativeName+"_Node",*p.Config.HDR);
            }
        } catch (...) { m_Compositor->removeWorkspace(w); throw; }
        w->setViewportModifier(Ogre::Vector4(viewport.Left,viewport.Top,viewport.Width,viewport.Height));
        w->setViewportModifierMask(0xff);
        w->addListener(this);
        return w;
    }
    void OgreCompositorSystem::ValidateOutput(const OgrePipelineDefinition& definition, OgreSceneManager& scene,
        Ogre::Camera* camera, TextureHandle target, ViewportSettings viewport, WorkspaceHandle exclude) const
    {
        for (const auto& [id,w]:m_Workspaces) {
            if (id==exclude.Value || !w->IsEnabled()) continue;
            if (w->Target==target && (!definition.Config.HDR || !EffectiveDefinition(*w).Config.HDR ||
                ViewportsOverlap(w->Viewport,viewport)))
                throw std::logic_error("Shared outputs require non-overlapping HDR viewports");
            if (w->Scene==&scene && w->Camera!=camera && scene.m_Reflections && scene.m_Reflections->IsConfigured())
                throw std::logic_error("Concurrent cameras with PCC require per-workspace capture coordination");
        }
    }
    const OgrePipelineDefinition& OgreCompositorSystem::EffectiveDefinition(const OgreWorkspace& w) const
    { return w.Variant ? *w.Variant : RequirePipeline(w.Pipeline); }
    void OgreCompositorSystem::ValidateCompatibility(const OgrePipelineDefinition& p, const OgrePipelineDefinition& other)
    {
        if (!p.OwnsDefinition || !other.OwnsDefinition)
            throw std::logic_error("Externally scripted workspaces require exclusive activation");
    }
    void OgreCompositorSystem::ValidateSharedState(const OgrePipelineDefinition& p, WorkspaceHandle exclude) const
    {
        for (const auto& [id,w] : m_Workspaces)
            if (id != exclude.Value && w->IsEnabled()) ValidateCompatibility(p,EffectiveDefinition(*w));
    }
    void OgreCompositorSystem::ApplySharedState(const OgrePipelineDefinition& p, OgreSceneManager& scene)
    {
        if (p.Config.Settings.Shadows) {
            scene.GetOgreMaterialSystem()->ApplyShadowSettings(*p.Config.Settings.Shadows);
            scene.GetOgreSceneManager()->setShadowDirectionalLightExtrusionDistance(
                p.Config.Settings.Shadows->DirectionalExtrusionDistance.value_or(scene.m_DefaultShadowExtrusion));
        }
        else {
            scene.GetOgreMaterialSystem()->ApplyShadowSettings(ShadowSettings{});
            scene.GetOgreSceneManager()->setShadowDirectionalLightExtrusionDistance(scene.m_DefaultShadowExtrusion);
        }
    }
    void OgreCompositorSystem::CreateWorkspace(WorkspaceHandle h, PipelineHandle pipeline, SceneManager& scene, Camera& camera, bool enabled, TextureHandle target, ViewportSettings viewport)
    { CreateWorkspaceInternal(h,pipeline,scene,camera,enabled,false,target,viewport); }
    void OgreCompositorSystem::CreateWorkspaceWithOutputs(WorkspaceHandle h,PipelineHandle pipeline,SceneManager& scene,Camera& camera,
        bool enabled,TextureHandle target,ViewportSettings viewport,const std::vector<TextureHandle>& outputs)
    { CreateWorkspaceInternal(h,pipeline,scene,camera,enabled,false,target,viewport,outputs); }

    void OgreCompositorSystem::CreateWorkspaceInternal(WorkspaceHandle h, PipelineHandle pipeline, SceneManager& scene, Camera& camera,
        bool enabled, bool legacy, TextureHandle target, ViewportSettings viewport, const std::vector<TextureHandle>& outputs)
    {
        ValidateViewport(viewport);
        if (!h || m_UsedWorkspaceHandles.contains(h.Value)) throw std::invalid_argument("Invalid or duplicate workspace");
        auto* s = dynamic_cast<OgreSceneManager*>(&scene); auto* c = dynamic_cast<OgreCamera*>(&camera);
        if (!s || !c) throw std::invalid_argument("Expected Ogre scene and camera");
        if (!legacy && !s->m_RendererOwned) throw std::invalid_argument("Explicit workspaces require renderer-owned scenes");
        auto& p = RequirePipeline(pipeline);
        if (enabled) { ValidateOutput(p,*s,c->GetOgreCamera(),target,viewport); ValidateSharedState(p); }
        m_UsedWorkspaceHandles.insert(h.Value);
        auto w = MakeUnique<OgreWorkspace>(); w->Identity = h.Value; w->Scene = s; w->Camera = c->GetOgreCamera(); w->Pipeline = pipeline; w->Target=target; w->Viewport=viewport;
        w->ExtraOutputs=outputs;
        auto [it, inserted] = m_Workspaces.emplace(h.Value, std::move(w));
        bool retained=false;
        std::size_t extraRetained=0;
        try
        {
            if (target) { ResourceManager::Get().RetainRenderTarget(target.AsResource()); retained=true; }
            for (auto output:outputs) {
                ResourceManager::Get().RetainRenderTarget(output.AsResource());
                ++extraRetained;
            }
            if (p.Config.HDR) it->second->Variant = BuildDefinition(p.Name,p.Config,true);
            const auto& effective = EffectiveDefinition(*it->second);
            it->second->Native = Instantiate(effective,*s,c->GetOgreCamera(),target,viewport,outputs);
            if (enabled) { ApplySharedState(p,*s); it->second->Native->setEnabled(true); }
            m_CreationOrder.push_back(h);
            m_OrderDirty = true;
        }
        catch (...) {
            if (it->second->Native) m_Compositor->removeWorkspace(it->second->Native);
            if (it->second->Variant) RemoveDefinition(*it->second->Variant);
            if (retained) ResourceManager::Get().ReleaseRenderTarget(target.AsResource());
            while (extraRetained) ResourceManager::Get().ReleaseRenderTarget(outputs[--extraRetained].AsResource());
            m_Workspaces.erase(it);
            throw;
        }
    }
    void OgreCompositorSystem::DestroyWorkspace(WorkspaceHandle h)
    {
        auto& w=RequireWorkspace(h);
        m_Compositor->removeWorkspace(w.Native);
        if (w.Variant) RemoveDefinition(*w.Variant);
        if (w.Target) ResourceManager::Get().ReleaseRenderTarget(w.Target.AsResource());
        for (const auto output:w.ExtraOutputs) ResourceManager::Get().ReleaseRenderTarget(output.AsResource());
        m_Workspaces.erase(h.Value);
        std::erase(m_CreationOrder,h);
        std::erase(m_ExplicitOrder,h);
    }
    void OgreCompositorSystem::SetWorkspaceEnabled(WorkspaceHandle h, bool enabled)
    {
        auto& w = RequireWorkspace(h); if (w.IsEnabled() == enabled) return;
        if (enabled) { const auto& p = EffectiveDefinition(w); ValidateOutput(p,*w.Scene,w.Camera,w.Target,w.Viewport,h); ValidateSharedState(p,h); ApplySharedState(p,*w.Scene); }
        w.LastHDRFrame = {};
        w.Native->setEnabled(enabled);
    }
    void OgreCompositorSystem::SetActiveWorkspace(WorkspaceHandle h)
    {
        // Explicit exclusive activation; SetWorkspaceEnabled supports distinct concurrent outputs.
        auto& w = RequireWorkspace(h); ApplySharedState(EffectiveDefinition(w), *w.Scene);
        for (auto& [id,other] : m_Workspaces) {
            if (other->IsEnabled() != (id == h.Value)) other->LastHDRFrame = {};
            other->Native->setEnabled(id == h.Value);
        }
    }
    void OgreCompositorSystem::Replace(WorkspaceHandle h, PipelineHandle pipeline, OgreSceneManager& s, Ogre::Camera* c, TextureHandle target)
    {
        auto& w = RequireWorkspace(h);
        const bool changingPipeline = w.Pipeline != pipeline;
        if (w.Scene!=&s && !w.StaticShadows.empty()) throw std::logic_error("Clear fixed shadows before changing scene");
        const auto& p = changingPipeline ? RequirePipeline(pipeline) : EffectiveDefinition(w);
        const bool enabled = w.IsEnabled();
        if (enabled) { ValidateOutput(p,s,c,target,w.Viewport,h); ValidateSharedState(p,h); }
        bool retained=false; Ogre::CompositorWorkspace* next=nullptr;
        Owner<OgrePipelineDefinition> variant;
        try {
            if (target && target!=w.Target) { ResourceManager::Get().RetainRenderTarget(target.AsResource()); retained=true; }
            if (changingPipeline && p.Config.HDR) variant = BuildDefinition(p.Name,p.Config,true);
            const auto& effective = variant ? *variant : p;
            next=Instantiate(effective,s,c,target,w.Viewport,w.ExtraOutputs);
            RestoreStaticShadows(w,effective,*next);
            if (!changingPipeline && p.Config.HDR && w.HDROverride)
                ApplyHDRParameters(*next,p.NativeName+"_Node",*w.HDROverride);
            if (enabled) ApplySharedState(p,s);
        } catch (...) { if (next) m_Compositor->removeWorkspace(next); if (variant) RemoveDefinition(*variant); if (retained) ResourceManager::Get().ReleaseRenderTarget(target.AsResource()); throw; }
        m_Compositor->removeWorkspace(w.Native);
        if (w.Target && w.Target!=target) ResourceManager::Get().ReleaseRenderTarget(w.Target.AsResource());
        if (changingPipeline && w.Variant) { RemoveDefinition(*w.Variant); w.Variant.reset(); }
        if (changingPipeline) { w.Variant=std::move(variant); w.SettingsOverride.reset(); w.HDROverride.reset(); }
        w.LastHDRFrame = {}; w.PreviousViewProjection.reset(); w.PreviousProjection.reset();
        w.Native = next; w.Pipeline = pipeline; w.Scene = &s; w.Camera = c; w.Target=target; next->setEnabled(enabled);
        m_OrderDirty = true;
    }
    void OgreCompositorSystem::SetWorkspacePipeline(WorkspaceHandle h, PipelineHandle p)
    { auto& w = RequireWorkspace(h); if (w.Pipeline != p) Replace(h,p,*w.Scene,w.Camera,w.Target); }
    void OgreCompositorSystem::SetWorkspaceBindings(WorkspaceHandle h, SceneManager& scene, Camera& camera)
    {
        auto* s = dynamic_cast<OgreSceneManager*>(&scene); auto* c = dynamic_cast<OgreCamera*>(&camera);
        if (!s || !c) throw std::invalid_argument("Expected Ogre scene and camera");
        if (!s->m_RendererOwned) throw std::invalid_argument("Explicit workspaces require renderer-owned scenes");
        auto& w=RequireWorkspace(h); Replace(h,w.Pipeline,*s,c->GetOgreCamera(),w.Target);
    }
    void OgreCompositorSystem::SetWorkspaceRenderTarget(WorkspaceHandle h, TextureHandle target)
    { auto& w=RequireWorkspace(h); if (target!=w.Target) Replace(h,w.Pipeline,*w.Scene,w.Camera,target); }
    void OgreCompositorSystem::ValidateReflectionConfiguration(const SceneManager& scene) const
    {
        const Ogre::Camera* camera=nullptr;
        for (const auto& [id,w]:m_Workspaces) if (w->IsEnabled() && w->Scene==&scene) {
            if (camera && camera!=w->Camera) throw std::logic_error("Disable other cameras before configuring PCC");
            camera=w->Camera;
        }
    }
    void OgreCompositorSystem::SetViewport(WorkspaceHandle h, ViewportSettings viewport)
    {
        ValidateViewport(viewport); auto& w=RequireWorkspace(h);
        const auto& definition = EffectiveDefinition(w);
        if (!definition.OwnsDefinition && !IsFullViewport(viewport))
            throw std::invalid_argument("Scripted workspaces require a full viewport");
        if (w.IsEnabled()) ValidateOutput(definition,*w.Scene,w.Camera,w.Target,viewport,h);
        w.Native->setViewportModifier(Ogre::Vector4(viewport.Left,viewport.Top,viewport.Width,viewport.Height));
        w.Native->setViewportModifierMask(0xff); w.Viewport=viewport;
    }
    WorkspaceSettings OgreCompositorSystem::GetWorkspaceSettings(WorkspaceHandle h) const
    {
        const auto& p = EffectiveDefinition(RequireWorkspace(h));
        if (!p.OwnsDefinition) throw std::logic_error("Scripted workspace owns its settings");
        return GetDefaultWorkspaceSettings(p.Config);
    }
    void OgreCompositorSystem::ApplyWorkspaceSettings(WorkspaceHandle h, const std::optional<WorkspaceSettings>& settings)
    {
        auto& w = RequireWorkspace(h);
        ReconfigureWorkspace(h,settings,w.HDROverride);
    }
    void OgreCompositorSystem::ReconfigureWorkspace(WorkspaceHandle h, const std::optional<WorkspaceSettings>& settings,
        const std::optional<HDRSettings>& hdr)
    {
        auto& w = RequireWorkspace(h);
        const auto& base = RequirePipeline(w.Pipeline);
        if (!base.OwnsDefinition) throw std::logic_error("Scripted pipelines own their settings");
        auto applied = settings ? MergeWorkspaceSettings(base.Config,*settings) : base.Config;
        if (hdr) applied.HDR = hdr;
        Owner<OgrePipelineDefinition> variant;
        Ogre::CompositorWorkspace* next = nullptr;
        const bool enabled = w.IsEnabled();
        try {
            if (settings || applied.HDR) variant = BuildDefinition(base.Name,applied,true);
            const auto& definition = variant ? *variant : base;
            if (enabled) ValidateSharedState(definition,h);
            next = Instantiate(definition,*w.Scene,w.Camera,w.Target,w.Viewport,w.ExtraOutputs);
            RestoreStaticShadows(w,definition,*next);
        } catch (...) {
            if (next) m_Compositor->removeWorkspace(next);
            if (variant) RemoveDefinition(*variant);
            throw;
        }
        m_Compositor->removeWorkspace(w.Native);
        if (w.Variant) RemoveDefinition(*w.Variant);
        w.Variant = std::move(variant);
        w.SettingsOverride = settings;
        w.HDROverride = hdr;
        w.Native = next;
        w.LastHDRFrame = {};
        w.PreviousViewProjection.reset();
        w.PreviousProjection.reset();
        next->setEnabled(enabled);
        m_OrderDirty = true;
    }
    void OgreCompositorSystem::ApplyHDRParameters(Ogre::CompositorWorkspace& workspace,const std::string& nodeName,const HDRSettings& s,float deltaSeconds, const Ogre::Matrix4* previousViewProjection)
    {
        ValidateHDRSettings(s);
        auto* node=workspace.findNode(Ogre::IdString(nodeName));
        if (!node) throw std::runtime_error("Missing built-in HDR node");
        // Resolve actual executable quad passes, not shared script definitions.
        // Do not cache pass pointers across native workspace recreation or resize.
        struct Binding { Ogre::Pass* Pass = nullptr; Ogre::Vector4 Value; };
        std::array<Binding,5> bindings{};
        unsigned seen=0;
        bool historyCopy=false;
        Ogre::Pass* aoPass=nullptr;
        Ogre::Pass* applyAoPass=nullptr;
        Ogre::Pass* ssrPass=nullptr;
        Ogre::Pass* aaPass=nullptr;
        Ogre::Pass* presentPass=nullptr;
        Ogre::Pass* dofPass=nullptr;
        Ogre::Pass* cinematicPass=nullptr;
        Ogre::Pass* motionPass=nullptr;
        Ogre::Pass* blurPass=nullptr;
        for (auto* pass:node->_getPasses()) {
            const auto id=pass->getDefinition()->mIdentifier;
            if (id==8107 || id==8108) {
                auto* quad=dynamic_cast<Ogre::CompositorPassQuad*>(pass);
                auto*& binding=id==8107?aoPass:applyAoPass;
                if (binding || !quad || !quad->getPass() || !quad->getPass()->hasFragmentProgram())
                    throw std::runtime_error("Invalid or duplicate SSAO pass");
                binding=quad->getPass();
                auto params=binding->getFragmentProgramParameters();
                for (const char* name : {"aoParams","depthParams","projectionParams"})
                    if (!params->_findNamedConstantDefinition(name,false))
                        throw std::runtime_error("Missing SSAO parameter binding");
                if (id==8107 && !params->_findNamedConstantDefinition("projectionOffset",false))
                    throw std::runtime_error("Missing SSAO projection offset");
                continue;
            }
            if (id==8109) {
                auto* quad=dynamic_cast<Ogre::CompositorPassQuad*>(pass);
                if (ssrPass || !quad || !quad->getPass() || !quad->getPass()->hasFragmentProgram())
                    throw std::runtime_error("Invalid or duplicate SSR pass");
                ssrPass=quad->getPass();
                auto params=ssrPass->getFragmentProgramParameters();
                for (const char* name : {"ssrParams","ssrQuality","depthParams","projectionParams","projectionOffset"})
                    if (!params->_findNamedConstantDefinition(name,false))
                        throw std::runtime_error("Missing SSR parameter binding");
                continue;
            }
            if (id==8110 || id==8111) {
                auto* quad=dynamic_cast<Ogre::CompositorPassQuad*>(pass);
                auto*& binding=id==8110?aaPass:presentPass;
                if (binding || !quad || !quad->getPass() || !quad->getPass()->hasFragmentProgram())
                    throw std::runtime_error("Invalid or duplicate AA/present pass");
                binding=quad->getPass();
                if (!binding->getFragmentProgramParameters()->_findNamedConstantDefinition(id==8110?"aaParams":"presentParams",false))
                    throw std::runtime_error("Missing AA/present parameter binding");
                continue;
            }
            if (id==8115 || id==8116) {
                auto* quad=dynamic_cast<Ogre::CompositorPassQuad*>(pass);
                auto*& binding=id==8115?motionPass:blurPass;
                if (binding || !quad || !quad->getPass() || !quad->getPass()->hasFragmentProgram())
                    throw std::runtime_error("Invalid or duplicate motion/blur pass");
                binding=quad->getPass();
                auto params=binding->getFragmentProgramParameters();
                if (id==8115) {
                    for (const char* name : {"motionParams","reproject0","reproject1","reproject2","reproject3"})
                        if (!params->_findNamedConstantDefinition(name,false)) throw std::runtime_error("Missing motion binding");
                } else if (!params->_findNamedConstantDefinition("blurParams",false))
                    throw std::runtime_error("Missing blur binding");
                continue;
            }
            if (id==8113 || id==8114) {
                auto* quad=dynamic_cast<Ogre::CompositorPassQuad*>(pass);
                auto*& binding=id==8113?dofPass:cinematicPass;
                if (binding || !quad || !quad->getPass() || !quad->getPass()->hasFragmentProgram())
                    throw std::runtime_error("Invalid or duplicate cinematic pass");
                binding=quad->getPass();
                auto params=binding->getFragmentProgramParameters();
                if (id==8113) {
                    for (const char* name : {"dofParams","depthParams","dofDepthMode"})
                        if (!params->_findNamedConstantDefinition(name,false)) throw std::runtime_error("Missing DOF binding");
                } else {
                    for (const char* name : {"gradeParams","lensParams","finishParams","lutParams"})
                        if (!params->_findNamedConstantDefinition(name,false)) throw std::runtime_error("Missing cinematic binding");
                }
                continue;
            }
            if (id==8106) {
                auto* copy=dynamic_cast<Ogre::CompositorPassQuad*>(pass);
                if (historyCopy || !copy || !copy->getPass() || !copy->getPass()->hasFragmentProgram())
                    throw std::runtime_error("Invalid HDR history copy pass");
                historyCopy=true; continue;
            }
            if (id<8101 || id>8105) continue;
            auto* quad=dynamic_cast<Ogre::CompositorPassQuad*>(pass);
            if (!quad || !quad->getPass() || !quad->getPass()->hasFragmentProgram())
                throw std::runtime_error("Invalid HDR quad pass");
            auto params=quad->getPass()->getFragmentProgramParameters();
            if (!params->_findNamedConstantDefinition("hdrParams",false) || (seen & (1u<<(id-8101))))
                throw std::runtime_error("Invalid or duplicate HDR parameter binding");
            if (id==8101 && !params->_findNamedConstantDefinition("adaptParams",false))
                throw std::runtime_error("Missing HDR exposure adaptation parameters");
            seen |= 1u<<(id-8101);
            Ogre::Vector4 value;
            switch(id) {
            case 8101: value=Ogre::Vector4(s.ExposureEV,s.MinAutoEV,s.MaxAutoEV,s.Exposure==ExposureMode::Automatic?1.f:0.f); break;
            case 8102: value=Ogre::Vector4(s.Bloom.Threshold,s.Bloom.SoftKnee,s.Bloom.Enabled?1.f:0.f,0.f); break;
            case 8103: value=Ogre::Vector4(s.Bloom.Radius,0.f,0.f,0.f); break;
            case 8104: value=Ogre::Vector4(0.f,s.Bloom.Radius,0.f,0.f); break;
            default: value=Ogre::Vector4(s.Bloom.Enabled?s.Bloom.Intensity:0.f,static_cast<float>(s.ToneMapping),0.f,0.f); break;
            }
            bindings[id-8101]={quad->getPass(),value};
        }
        const auto& c=s.Cinematic;
        const unsigned required = s.Bloom.Enabled ? 31u : 17u;
        if (seen != required || !historyCopy || !presentPass ||
            (s.SSAO.Enabled && (!aoPass || !applyAoPass)) || (s.SSR.Enabled && !ssrPass) ||
            (s.AntiAliasing.Mode == AntiAliasingMode::FXAA && !aaPass) ||
            (c.DepthOfField && !dofPass) || (c.CameraMotionBlur && !motionPass) ||
            (UsesCinematicPass(c) && !cinematicPass) ||
            ((c.GaussianBlurRadius != 0.f || c.RadialBlurStrength != 0.f) && !blurPass))
            throw std::runtime_error("Incomplete built-in HDR/SSAO/SSR pass set");
        // Use the camera's conventional [-1,+1] projection, independently of reverse-Z.
        // Vulkan depth samples are remapped in the shader. Full viewport only.
        const auto* camera=workspace.getDefaultCamera();
        if (!camera) throw std::runtime_error("Missing HDR camera");
        const auto& projection=camera->getProjectionMatrix();
        const bool reversed=Ogre::Root::getSingleton().getRenderSystem()->isReverseDepth();
        const bool supported=!camera->isCustomProjectionMatrixEnabled() && !camera->isCustomNearClipPlaneEnabled();
        if ((s.SSAO.Enabled || s.SSR.Enabled || s.Cinematic.DepthOfField || s.Cinematic.CameraMotionBlur) && !supported) throw std::invalid_argument("Screen-space effects require a standard camera projection");
        const auto depth=Ogre::Vector4(projection[2][2],projection[2][3],projection[3][2],projection[3][3]);
        const auto xy=Ogre::Vector4(projection[0][0],projection[1][1],reversed?1.f:0.f,s.SSAO.Enabled?1.f:0.f);
        const auto ao=Ogre::Vector4(s.SSAO.Radius,s.SSAO.Intensity,s.SSAO.Bias,static_cast<float>(s.SSAO.SampleCount));
        for (auto* p:{aoPass,applyAoPass}) {
            if (!p) continue;
            auto params=p->getFragmentProgramParameters();
            params->setNamedConstant("aoParams",ao);
            params->setNamedConstant("depthParams",depth);
            params->setNamedConstant("projectionParams",xy);
        }
        if (aoPass) aoPass->getFragmentProgramParameters()->setNamedConstant("projectionOffset",
            Ogre::Vector4(projection[0][2],projection[1][2],projection[0][3],projection[1][3]));
        if (ssrPass) {
            auto ssr=ssrPass->getFragmentProgramParameters();
            ssr->setNamedConstant("ssrParams",Ogre::Vector4(s.SSR.MaxDistance,s.SSR.Thickness,s.SSR.Intensity,s.SSR.SurfaceBias));
            ssr->setNamedConstant("ssrQuality",Ogre::Vector4(static_cast<float>(s.SSR.MaxSteps),s.SSR.EdgeFade,0.f,0.f));
            ssr->setNamedConstant("depthParams",depth);
            ssr->setNamedConstant("projectionParams",Ogre::Vector4(projection[0][0],projection[1][1],reversed?1.f:0.f,s.SSR.Enabled?1.f:0.f));
            ssr->setNamedConstant("projectionOffset",Ogre::Vector4(projection[0][2],projection[1][2],projection[0][3],projection[1][3]));
        }
        if (motionPass) {
            auto motion=motionPass->getFragmentProgramParameters();
            Ogre::Matrix4 reprojection=Ogre::Matrix4::IDENTITY;
            const bool motionEnabled=c.CameraMotionBlur && c.MotionStrength>0.f && c.MaxMotionPixels>0.f && previousViewProjection && deltaSeconds>0.f && deltaSeconds<=0.1f;
            if (motionEnabled) reprojection=(*previousViewProjection)*(projection*camera->getViewMatrix()).inverse();
            motion->setNamedConstant("motionParams",Ogre::Vector4(motionEnabled?c.MotionStrength:0.f,c.MaxMotionPixels,reversed?1.f:0.f,0.f));
            motion->setNamedConstant("reproject0",Ogre::Vector4(reprojection[0][0],reprojection[0][1],reprojection[0][2],reprojection[0][3]));
            motion->setNamedConstant("reproject1",Ogre::Vector4(reprojection[1][0],reprojection[1][1],reprojection[1][2],reprojection[1][3]));
            motion->setNamedConstant("reproject2",Ogre::Vector4(reprojection[2][0],reprojection[2][1],reprojection[2][2],reprojection[2][3]));
            motion->setNamedConstant("reproject3",Ogre::Vector4(reprojection[3][0],reprojection[3][1],reprojection[3][2],reprojection[3][3]));
        }
        if (blurPass) blurPass->getFragmentProgramParameters()->setNamedConstant("blurParams",Ogre::Vector4(c.GaussianBlurRadius,c.RadialBlurStrength,0.f,0.f));
        if (dofPass) {
            auto dof=dofPass->getFragmentProgramParameters();
            dof->setNamedConstant("dofParams",Ogre::Vector4(c.DepthOfField?1.f:0.f,c.FocusDistance,c.FocalRange,c.MaxBlurRadius));
            dof->setNamedConstant("depthParams",depth);
            dof->setNamedConstant("dofDepthMode",Ogre::Vector4(reversed?1.f:0.f,0.f,0.f,0.f));
        }
        if (cinematicPass) {
            auto cinema=cinematicPass->getFragmentProgramParameters();
            auto* lut=RequireColorLUT(c);
            if (cinematicPass->getNumTextureUnitStates()!=2) throw std::runtime_error("Missing color LUT texture unit");
            auto* lutUnit=cinematicPass->getTextureUnitState(1);
            if (lut) lutUnit->_setTexturePtr(lut->GetOgreTexture());
            else lutUnit->setTextureName("PLAGC_LUTIdentity.png");
            cinema->setNamedConstant("lutParams",Ogre::Vector4(lut?c.LUTStrength:0.f,static_cast<float>(c.LUTSize),0.f,0.f));
            cinema->setNamedConstant("gradeParams",Ogre::Vector4(c.Saturation,c.Contrast,c.Brightness,c.Temperature));
            cinema->setNamedConstant("lensParams",Ogre::Vector4(c.Vignette,c.FilmGrain,c.ChromaticAberration,c.LensDistortion));
            const float grainFrame=static_cast<float>(std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count()%60000);
            cinema->setNamedConstant("finishParams",Ogre::Vector4(c.Tint,c.Sharpening,grainFrame,0.f));
        }
        if (aaPass) aaPass->getFragmentProgramParameters()->setNamedConstant("aaParams",
            Ogre::Vector4(s.AntiAliasing.Mode==AntiAliasingMode::FXAA?1.f:0.f,
                s.AntiAliasing.EdgeThreshold,s.AntiAliasing.MinEdgeThreshold,0.f));
        presentPass->getFragmentProgramParameters()->setNamedConstant("presentParams",
            Ogre::Vector4(static_cast<float>(s.Upscaling),s.UpscaleSharpness,0.f,0.f));
        for (auto& b:bindings) if (b.Pass) b.Pass->getFragmentProgramParameters()->setNamedConstant("hdrParams",b.Value);
        bindings[0].Pass->getFragmentProgramParameters()->setNamedConstant("adaptParams",
            Ogre::Vector4(s.TemporalAdaptation?1.f:0.f,s.AdaptationUp,s.AdaptationDown,deltaSeconds));
    }
    HDRSettings OgreCompositorSystem::GetHDRSettings(WorkspaceHandle h) const
    {
        const auto& w=RequireWorkspace(h); const auto& config=EffectiveDefinition(w).Config;
        if (!config.HDR) throw std::logic_error("Workspace has no built-in HDR pipeline");
        return w.HDROverride.value_or(*RequirePipeline(w.Pipeline).Config.HDR);
    }
    void OgreCompositorSystem::SetHDRSettings(WorkspaceHandle h,const std::optional<HDRSettings>& settings)
    {
        auto& w=RequireWorkspace(h);
        const auto& base = RequirePipeline(w.Pipeline).Config;
        if (!base.HDR) throw std::logic_error("Workspace has no built-in HDR pipeline");
        const auto requested = settings.value_or(*base.HDR);
        ValidateHDRSettings(requested);
        const auto current=GetHDRSettings(h);
        if (HDRPasses(requested) != HDRPasses(current) || requested.Cinematic.ColorLUT!=current.Cinematic.ColorLUT) {
            ReconfigureWorkspace(h,w.SettingsOverride,settings);
            return;
        }
        ApplyHDRParameters(*w.Native,EffectiveDefinition(w).NativeName+"_Node",requested);
        w.HDROverride = settings;
    }
    bool OgreCompositorSystem::HasScene(const OgreSceneManager& s, bool excludeLegacy) const
    { for (const auto& [id,w] : m_Workspaces) if ((!excludeLegacy || id != m_LegacyWorkspace.Value) && w->Scene == &s) return true; return false; }
    bool OgreCompositorSystem::HasCamera(const Ogre::Camera* c, bool excludeLegacy) const
    { for (const auto& [id,w] : m_Workspaces) if ((!excludeLegacy || id != m_LegacyWorkspace.Value) && w->Camera == c) return true; return false; }
    bool OgreCompositorSystem::HasEnabledWorkspaces() const
    { for (const auto& [id,w] : m_Workspaces) if (w->IsEnabled()) return true; return false; }
    void OgreCompositorSystem::SetWorkspaceExternalOutputs(WorkspaceHandle h,const std::vector<TextureHandle>& outputs)
    {
        auto& w=RequireWorkspace(h);
        if (outputs==w.ExtraOutputs) return;
        auto requested=outputs;
        std::size_t retained=0;
        Ogre::CompositorWorkspace* next=nullptr;
        const auto& definition=EffectiveDefinition(w);
        try {
            for (const auto output:requested) {
                ResourceManager::Get().RetainRenderTarget(output.AsResource());
                ++retained;
            }
            next=Instantiate(definition,*w.Scene,w.Camera,w.Target,w.Viewport,requested);
            RestoreStaticShadows(w,definition,*next);
        } catch (...) {
            if (next) m_Compositor->removeWorkspace(next);
            while (retained) ResourceManager::Get().ReleaseRenderTarget(requested[--retained].AsResource());
            throw;
        }
        const bool enabled=w.IsEnabled();
        m_Compositor->removeWorkspace(w.Native);
        for (auto output:w.ExtraOutputs) ResourceManager::Get().ReleaseRenderTarget(output.AsResource());
        w.ExtraOutputs=std::move(requested);
        w.Native=next;
        next->setEnabled(enabled);
        m_OrderDirty = true;
    }
    std::vector<WorkspaceHandle> OgreCompositorSystem::GetExecutionOrder() const
    {
        auto ordered=m_ExplicitOrder;
        for (auto it=m_CreationOrder.rbegin(); it!=m_CreationOrder.rend(); ++it)
            if (RequireWorkspace(*it).Target && std::find(ordered.begin(),ordered.end(),*it)==ordered.end())
                ordered.push_back(*it);
        for (auto h:m_CreationOrder)
            if (!RequireWorkspace(h).Target && std::find(ordered.begin(),ordered.end(),h)==ordered.end())
                ordered.push_back(h);
        return ordered;
    }
    void OgreCompositorSystem::SetWorkspaceOrder(const std::vector<WorkspaceHandle>& order)
    {
        std::unordered_set<std::uint64_t> seen;
        for (auto h:order) {
            (void)RequireWorkspace(h);
            if (!seen.insert(h.Value).second) throw std::invalid_argument("Duplicate workspace in execution order");
        }
        auto previous=m_ExplicitOrder;
        m_ExplicitOrder=order;
        try { RebuildWorkspaceOrder(GetExecutionOrder()); }
        catch (...) { m_ExplicitOrder=std::move(previous); throw; }
        m_OrderDirty=false;
    }
    void OgreCompositorSystem::RebuildWorkspaceOrder(const std::vector<WorkspaceHandle>& order)
    {
        struct Replacement { OgreWorkspace* Workspace; Ogre::CompositorWorkspace* New; };
        std::vector<Replacement> pending;
        pending.reserve(order.size());
        try {
            // Ogre applies queued insertions in submission order. Inserting at zero
            // from last to first puts all PLAGC workspaces in the requested order.
            for (auto it=order.rbegin(); it!=order.rend(); ++it) {
                auto& w=RequireWorkspace(*it);
                const auto& definition=EffectiveDefinition(w);
                auto* next=Instantiate(definition,*w.Scene,w.Camera,w.Target,w.Viewport,w.ExtraOutputs,0);
                pending.push_back({&w,next});
                RestoreStaticShadows(w,definition,*next);
                if (definition.Config.HDR && w.HDROverride)
                    ApplyHDRParameters(*next,definition.NativeName+"_Node",*w.HDROverride);
            }
        } catch (...) {
            for (const auto& next:pending) m_Compositor->removeWorkspace(next.New);
            throw;
        }
        for (const auto& next:pending) {
            auto& w=*next.Workspace;
            const bool enabled=w.IsEnabled();
            m_Compositor->removeWorkspace(w.Native);
            w.Native=next.New;
            w.Native->setEnabled(enabled);
            w.LastHDRFrame={};
            w.PreviousViewProjection.reset();
            w.PreviousProjection.reset();
        }
    }
    void OgreCompositorSystem::ValidateEnabledWorkspaces()
    {
        const auto order=GetExecutionOrder();
        if (m_OrderDirty) {
            if (order.size()>1) RebuildWorkspaceOrder(order);
            m_OrderDirty=false;
        }
        std::unordered_map<const Ogre::TextureGpu*,std::size_t> lastProducer;
        for (std::size_t index=0;index<order.size();++index) {
            const auto& w=RequireWorkspace(order[index]);
            if (w.IsEnabled() && w.Target) lastProducer[w.Native->getFinalTarget()]=index;
        }
        for (std::size_t index=0;index<order.size();++index) {
            const auto id=order[index].Value;
            const auto& w=m_Workspaces.at(id);
            if (!w->IsEnabled()) continue;
            if (!w->IsValid()) throw std::runtime_error("Invalid enabled workspace");
            const auto& definition=EffectiveDefinition(*w);
            const auto validateTexture=[&](const Ogre::TextureGpu* texture) {
                if (!texture || !texture->isRenderToTexture()) return;
                if (texture==w->Native->getFinalTarget())
                    throw std::logic_error("A workspace cannot sample a texture it is rendering to");
                if (auto it=lastProducer.find(texture); it!=lastProducer.end() && it->second>=index)
                    throw std::logic_error("Render texture producers must execute before consumers");
            };
            std::unordered_set<const Ogre::HlmsDatablock*> validated;
            for (const auto& [itemId,record]:w->Scene->m_Items) {
                const auto* item=record.Native;
                const auto queue=item->getRenderQueueGroup();
                if (!item->isVisible() || !item->getParentSceneNode() ||
                    !(item->getVisibilityFlags() & definition.Config.ScenePass.VisibilityMask.value_or(0xffffffffu)) ||
                    queue < definition.Config.ScenePass.FirstRenderQueue.value_or(0) ||
                    queue >= definition.Config.ScenePass.LastRenderQueue.value_or(255)) continue;
                for (std::size_t i=0;i<item->getNumSubItems();++i) {
                    const auto* pbs=dynamic_cast<const Ogre::HlmsPbsDatablock*>(item->getSubItem(i)->getDatablock());
                    if (pbs && pbs->getTransparencyMode()==Ogre::HlmsPbsDatablock::Refractive &&
                        (definition.OwnsDefinition && (!definition.Config.Refraction || queue<200)))
                        throw std::logic_error("A visible refractive PBS subitem requires a refraction pipeline and render queue 200 or later");
                    const auto* block=item->getSubItem(i)->getDatablock();
                    if (!validated.insert(block).second) continue;
                    if (pbs) {
                        for (std::uint8_t slot=0;slot<Ogre::NUM_PBSM_TEXTURE_TYPES;++slot)
                            validateTexture(pbs->getTexture(slot));
                    } else if (const auto* unlit=dynamic_cast<const Ogre::HlmsUnlitDatablock*>(block)) {
                        for (std::uint8_t slot=0;slot<Ogre::NUM_UNLIT_TEXTURE_TYPES;++slot)
                            validateTexture(unlit->getTexture(slot));
                    }
                }
            }
            ValidateOutput(definition,*w->Scene,w->Camera,w->Target,w->Viewport,WorkspaceHandle{id});
            ValidateSharedState(definition,WorkspaceHandle{id});
        }
    }
    void OgreCompositorSystem::workspacePreUpdate(Ogre::CompositorWorkspace* native)
    {
        for (auto& [id,w] : m_Workspaces) {
            if (w->Native != native) continue;
            const auto& definition = EffectiveDefinition(*w);
            ApplySharedState(definition,*w->Scene);
            w->Scene->GetOgreMaterialSystem()->BindSceneEffects(w->Scene,w->Camera);
            if (w->Scene->m_Reflections)
                if (auto* planar=w->Scene->m_Reflections->GetPlanarNative()) planar->beginFrame();
            if (definition.OwnsDefinition && w->Camera->getAutoAspectRatio()) {
                const auto* target = native->getFinalTarget();
                if (target && target->getWidth() && target->getHeight()) {
                    m_AspectCamera = w->Camera;
                    m_SavedAspect = w->Camera->getAspectRatio();
                    w->Camera->setAspectRatio(static_cast<float>(target->getWidth()) * w->Viewport.Width /
                        (static_cast<float>(target->getHeight()) * w->Viewport.Height));
                    w->Camera->setAutoAspectRatio(false);
                }
            }
            try { if (definition.Config.HDR) PrepareHDRFrame(*w); }
            catch (...) { workspacePosUpdate(native); throw; }
            return;
        }
    }
    void OgreCompositorSystem::workspacePosUpdate(Ogre::CompositorWorkspace*) { FinishFrame(); }
    void OgreCompositorSystem::FinishFrame() noexcept
    {
        if (m_AspectCamera) {
            m_AspectCamera->setAspectRatio(*m_SavedAspect);
            m_AspectCamera->setAutoAspectRatio(true);
            m_AspectCamera = nullptr;
            m_SavedAspect.reset();
        }
    }
    void OgreCompositorSystem::passEarlyPreExecute(Ogre::CompositorPass* pass)
    {
        if (pass->getType()!=Ogre::PASS_SCENE) return;
        const auto* definition=static_cast<const Ogre::CompositorPassSceneDef*>(pass->getDefinition());
        if (definition->mShadowNodeRecalculation==Ogre::SHADOW_NODE_CASTER_PASS || definition->mIdentifier==8120) return;
        const auto* native=pass->getParentNode()->getWorkspace();
        for (auto& [id,w]:m_Workspaces) {
            if (w->Native!=native || !w->Scene->m_Reflections) continue;
            if (auto* planar=w->Scene->m_Reflections->GetPlanarNative()) {
                auto* camera=static_cast<Ogre::CompositorPassScene*>(pass)->getCamera();
                planar->update(camera,camera->getAutoAspectRatio() ? pass->getViewportAspectRatio(0u) : camera->getAspectRatio());
            }
            return;
        }
    }
    void OgreCompositorSystem::PrepareHDRFrame(OgreWorkspace& w)
    {
        const auto& definition = EffectiveDefinition(w);
        const auto now=std::chrono::steady_clock::now();
        const float dt=w.LastHDRFrame==std::chrono::steady_clock::time_point{} ? 0.f :
            std::clamp(std::chrono::duration<float>(now-w.LastHDRFrame).count(),0.f,0.25f);
        const auto settings=w.HDROverride.value_or(*RequirePipeline(w.Pipeline).Config.HDR);
        const auto& projection=w.Camera->getProjectionMatrix();
        const auto position=w.Camera->getDerivedPosition();
        const auto orientation=w.Camera->getDerivedOrientation();
        const auto& cinema=settings.Cinematic;
        const bool translationCut=cinema.CameraCutDistance>0.f &&
            (position-w.PreviousPosition).squaredLength()>cinema.CameraCutDistance*cinema.CameraCutDistance;
        const float cosine=std::clamp(std::abs(static_cast<float>(orientation.Dot(w.PreviousOrientation))),0.f,1.f);
        const bool rotationCut=cinema.CameraCutAngleDegrees>0.f &&
            cosine<std::cos(cinema.CameraCutAngleDegrees*0.00872664626f);
        const auto* previous=(dt>0.f && !translationCut && !rotationCut && w.PreviousViewProjection && w.PreviousProjection && *w.PreviousProjection==projection)
            ? &*w.PreviousViewProjection : nullptr;
        ApplyHDRParameters(*w.Native,definition.NativeName+"_Node",settings,dt,previous);
        if (settings.Cinematic.CameraMotionBlur) {
            w.PreviousViewProjection=projection*w.Camera->getViewMatrix();
            w.PreviousProjection=projection;
            w.PreviousPosition=position; w.PreviousOrientation=orientation;
        } else {
            w.PreviousViewProjection.reset();
            w.PreviousProjection.reset();
        }
        w.LastHDRFrame=now;
    }
    void OgreCompositorSystem::PrepareReflectionFrame(OgreMaterialSystem& materials)
    {
        std::unordered_set<OgreSceneManager*> updated;
        OgreWorkspace* capture=nullptr;
        for (const auto& [id,w]:m_Workspaces) {
            if (!w->IsEnabled()) continue;
            if (w->Scene->m_GI && updated.insert(w->Scene).second) w->Scene->m_GI->PrepareFrame();
            if (w->Scene->m_Reflections && w->Scene->m_Reflections->IsConfigured()) capture=w.get();
        }
        materials.BindSceneEffects(capture ? capture->Scene : nullptr,capture ? capture->Camera : nullptr);
        materials.PrepareReflectionFrame(capture ? capture->Scene : nullptr,capture ? capture->Camera : nullptr);
    }
    void OgreCompositorSystem::SetLegacyScene(SceneManager& scene, Camera& camera, const WorkspaceConfig& config)
    {
        PipelineHandle p{NextCompositorIdentity()}; WorkspaceHandle w{NextCompositorIdentity()};
        PipelineConfig definition; definition.Settings = config;
        CreatePipeline(p,"plagc.Legacy." + std::to_string(p.Value),definition);
        try { CreateWorkspaceInternal(w,p,scene,camera,false,true); SetActiveWorkspace(w); }
        catch (...) { if (m_Workspaces.contains(w.Value)) DestroyWorkspace(w); DestroyPipeline(p); throw; }
        ClearLegacyScene(); m_LegacyPipeline = p; m_LegacyWorkspace = w;
    }
    void OgreCompositorSystem::ClearLegacyScene()
    {
        if (m_LegacyWorkspace) { DestroyWorkspace(m_LegacyWorkspace); m_LegacyWorkspace = {}; }
        if (m_LegacyPipeline) { DestroyPipeline(m_LegacyPipeline); m_LegacyPipeline = {}; }
    }
    void OgreCompositorSystem::Clear()
    {
        while (!m_Workspaces.empty()) DestroyWorkspace(WorkspaceHandle{m_Workspaces.begin()->first});
        while (!m_Pipelines.empty()) DestroyPipeline(PipelineHandle{m_Pipelines.begin()->first});
        m_LegacyWorkspace = {}; m_LegacyPipeline = {};
    }
    namespace {
        unsigned ShadowKey(LocalShadowSlot slot) { return (slot.Type==LocalShadowType::Spot ? 16u:0u)+slot.Index; }
        LocalShadowSlot ShadowSlot(unsigned key) { return {key>=16?LocalShadowType::Spot:LocalShadowType::Point,static_cast<std::uint8_t>(key%16)}; }
    }
    std::size_t OgreCompositorSystem::NativeShadowIndex(const OgrePipelineDefinition& p, LocalShadowSlot slot)
    {
        ValidateLocalShadowSlot(slot);
        if (!p.Config.Settings.Shadows || p.ShadowName.empty()) throw std::logic_error("Generated shadow pipeline required");
        const auto& s=*p.Config.Settings.Shadows;
        if (slot.Index >= (slot.Type==LocalShadowType::Point?s.MaxPointLights:s.MaxSpotLights))
            throw std::invalid_argument("Shadow slot exceeds configured capacity");
        return (s.DirectionalResolution?s.PssmSplits:0u)+(slot.Type==LocalShadowType::Spot?s.MaxPointLights:0u)+slot.Index;
    }
    void OgreCompositorSystem::RestoreStaticShadows(const OgreWorkspace& w,const OgrePipelineDefinition& p,Ogre::CompositorWorkspace& native)
    {
        if (w.StaticShadows.empty()) return;
        auto* node=native.findShadowNode(Ogre::IdString(p.ShadowName));
        if (!node) throw std::logic_error("Missing native shadow node");
        for (const auto& [key,light]:w.StaticShadows) {
            auto slot=ShadowSlot(key); auto index=NativeShadowIndex(p,slot);
            auto it=w.Scene->m_Lights.find(light);
            if (it==w.Scene->m_Lights.end() || !node->isShadowMapIdxInValidRange(static_cast<Ogre::uint32>(index)))
                throw std::logic_error("Static shadow light or map no longer available");
            node->setLightFixedToShadowMap(index,it->second.Native);
            node->setStaticShadowMapDirty(index,true);
        }
    }
    void OgreCompositorSystem::SetStaticShadow(WorkspaceHandle h,SceneManager& scene,SceneLightHandle light,LocalShadowSlot slot)
    {
        auto& w=RequireWorkspace(h);
        if (w.Scene!=&scene) throw std::invalid_argument("Static shadow light belongs to a different scene");
        const auto& p=EffectiveDefinition(w); const auto index=NativeShadowIndex(p,slot);
        auto it=w.Scene->m_Lights.find(light);
        const auto type=slot.Type==LocalShadowType::Point?LightType::Point:LightType::Spot;
        if (it==w.Scene->m_Lights.end() || it->second.Wrapper->GetType()!=type || !it->second.Wrapper->GetCastShadows())
            throw std::invalid_argument("Expected matching shadow-casting local light");
        const auto key=ShadowKey(slot);
        for (const auto& [other,existing]:w.StaticShadows)
            if (existing==light && other!=key) throw std::invalid_argument("Light already bound to another shadow slot");
        auto* node=w.Native->findShadowNode(Ogre::IdString(p.ShadowName));
        if (!node || !node->isShadowMapIdxInValidRange(static_cast<Ogre::uint32>(index))) throw std::logic_error("Native shadow map unavailable");
        auto old=w.StaticShadows.find(key);
        if (old!=w.StaticShadows.end()) {
            // Explicitly clear first to avoid ambiguous native rebinding.
            if (old->second!=light) throw std::logic_error("Clear the existing static shadow slot first");
            node->setStaticShadowMapDirty(index,true); return;
        }
        w.StaticShadows.emplace(key,light);
        try { node->setLightFixedToShadowMap(index,it->second.Native); node->setStaticShadowMapDirty(index,true); }
        catch (...) { w.StaticShadows.erase(key); throw; }
    }
    void OgreCompositorSystem::ClearStaticShadow(WorkspaceHandle h,LocalShadowSlot slot)
    {
        auto& w=RequireWorkspace(h); const auto& p=EffectiveDefinition(w);
        const auto index=NativeShadowIndex(p,slot); auto it=w.StaticShadows.find(ShadowKey(slot));
        if (it==w.StaticShadows.end()) throw std::invalid_argument("Static shadow slot is not bound");
        auto* node=w.Native->findShadowNode(Ogre::IdString(p.ShadowName));
        if (!node) throw std::logic_error("Native shadow node unavailable");
        node->setLightFixedToShadowMap(index,nullptr); w.StaticShadows.erase(it);
    }
    void OgreCompositorSystem::InvalidateShadows(WorkspaceHandle h)
    {
        auto& w=RequireWorkspace(h); const auto& p=EffectiveDefinition(w);
        if (w.StaticShadows.empty()) return; // Dynamic maps are rendered every frame.
        auto* node=w.Native->findShadowNode(Ogre::IdString(p.ShadowName));
        if (!node) throw std::logic_error("Native shadow node unavailable");
        for (const auto& [key,light]:w.StaticShadows) node->setStaticShadowMapDirty(NativeShadowIndex(p,ShadowSlot(key)),true);
    }
    bool OgreCompositorSystem::HasStaticShadowLight(const OgreSceneManager& scene,SceneLightHandle light) const
    {
        for (const auto& [id,w]:m_Workspaces) if (w->Scene==&scene)
            for (const auto& [key,bound]:w->StaticShadows) if (bound==light) return true;
        return false;
    }
    void OgreCompositorSystem::ResetCameraHistory(WorkspaceHandle h)
    {
        auto& w=RequireWorkspace(h); w.PreviousViewProjection.reset(); w.PreviousProjection.reset();
        w.LastHDRFrame={};
    }
    void OgreCompositorSystem::BuildShadowNode(const std::string& name, const ShadowSettings& settings)
    {
        ValidateShadowSettings(settings);
        const auto caps = m_Backend.GetDeviceInfo();
        const auto cubeResolution = settings.PointCubemapResolution ? settings.PointCubemapResolution : settings.PointResolution;
        const auto fits2D = [&](std::uint32_t size) { return !caps.MaxTexture2D || size <= caps.MaxTexture2D; };
        if ((settings.DirectionalResolution && caps.MaxTexture2D && settings.DirectionalResolution > caps.MaxTexture2D / 2) ||
            (settings.MaxSpotLights && !fits2D(settings.SpotResolution)) ||
            (settings.MaxPointLights && (!fits2D(settings.PointResolution) || (caps.MaxCubemap && cubeResolution > caps.MaxCubemap))))
            throw std::invalid_argument("Shadow atlas or cubemap exceeds device capabilities");

        Ogre::ShadowNodeHelper::ShadowParamVec params;
        std::uint8_t atlas = 0;
        if (settings.DirectionalResolution)
        {
            Ogre::ShadowNodeHelper::ShadowParam shadow{};
            shadow.technique = Ogre::SHADOWMAP_PSSM;
            shadow.numPssmSplits = settings.PssmSplits;
            shadow.atlasId = atlas++;
            shadow.addLightType(Ogre::Light::LT_DIRECTIONAL);
            for (std::uint8_t split = 0; split < settings.PssmSplits; ++split)
            {
                const auto size = settings.DirectionalResolution;
                shadow.resolution[split] = Ogre::ShadowNodeHelper::Resolution(size, size);
                shadow.atlasStart[split] = Ogre::ShadowNodeHelper::Resolution((split % 2) * size, (split / 2) * size);
            }
            params.push_back(shadow);
        }

        for (std::uint8_t i = 0; i < settings.MaxPointLights; ++i)
        {
            Ogre::ShadowNodeHelper::ShadowParam shadow{};
            shadow.technique = Ogre::SHADOWMAP_FOCUSED;
            shadow.atlasId = atlas++;
            shadow.addLightType(Ogre::Light::LT_POINT);
            shadow.resolution[0] = Ogre::ShadowNodeHelper::Resolution(settings.PointResolution, settings.PointResolution);
            shadow.atlasStart[0] = Ogre::ShadowNodeHelper::Resolution(0, 0);
            params.push_back(shadow);
        }

        for (std::uint8_t i = 0; i < settings.MaxSpotLights; ++i)
        {
            Ogre::ShadowNodeHelper::ShadowParam shadow{};
            shadow.technique = Ogre::SHADOWMAP_FOCUSED;
            shadow.atlasId = atlas++;
            shadow.addLightType(Ogre::Light::LT_SPOTLIGHT);
            shadow.resolution[0] = Ogre::ShadowNodeHelper::Resolution(settings.SpotResolution, settings.SpotResolution);
            shadow.atlasStart[0] = Ogre::ShadowNodeHelper::Resolution(0, 0);
            params.push_back(shadow);
        }

        Ogre::ShadowNodeHelper::createShadowNodeWithSettings(m_Compositor,
            m_Backend.GetOgreRoot().getRenderSystem()->getCapabilities(), name, params, settings.Filter == ShadowFilter::ESM,
            cubeResolution ? cubeResolution : 512u, settings.PssmLambda, settings.SplitPadding, settings.SplitBlend, settings.SplitFade,
            settings.StableSplits, settings.VisibilityMask.value_or(Ogre::VisibilityFlags::RESERVED_VISIBILITY_FLAGS),
            settings.FocusedPadding, settings.FirstRenderQueue, settings.LastRenderQueue);
    }

}
