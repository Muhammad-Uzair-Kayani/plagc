#include "pch.h"
#include "GlobalIlluminationSystem.h"
#include "SceneManager.h"
#include "MaterialSystem.h"
#if __has_include(<OgreIrradianceVolume.h>)
#include <OgreIrradianceVolume.h>
#else
#include <InstantRadiosity/OgreIrradianceVolume.h>
#endif
#if __has_include(<OgreIrradianceField.h>)
#include <OgreIrradianceField.h>
#else
#include <IrradianceField/OgreIrradianceField.h>
#endif
#if __has_include(<OgreVctVoxelizer.h>)
#include <OgreVctVoxelizer.h>
#include <OgreVctLighting.h>
#else
#include <Vct/OgreVctVoxelizer.h>
#include <Vct/OgreVctLighting.h>
#endif
#include <OgreId.h>
#include <OgreItem.h>
#include <OgreRenderSystem.h>
#include <OgreRenderSystemCapabilities.h>
#include <Math/Simple/OgreAabb.h>
#include <algorithm>
#include <OgreInstantRadiosity.h>
#include <OgreForwardPlusBase.h>
#include <OgreSceneManager.h>
#include <OgreRoot.h>
#include <Compositor/OgreCompositorManager2.h>
namespace plagc
{
    namespace {
        Owner<Ogre::IrradianceField> PrepareField(Ogre::SceneManager* scene,
            const IrradianceFieldSettings& settings,Ogre::VctLighting* lighting)
        {
            auto& root=Ogre::Root::getSingleton();
            const auto* caps=root.getRenderSystem()->getCapabilities();
            if (!caps->hasCapability(Ogre::RSC_COMPUTE_PROGRAM))
                throw std::logic_error("Irradiance field integration requires GPU compute");
            Ogre::IrradianceFieldSettings native;
            native.mNumProbes[0]=settings.ProbesX;
            native.mNumProbes[1]=settings.ProbesY;
            native.mNumProbes[2]=settings.ProbesZ;
            native.mDepthProbeResolution=settings.DepthResolution;
            native.mIrradianceResolution=settings.IrradianceResolution;
            native.mNumRaysPerPixel=settings.RaysPerPixel;
            if (!settings.RasterWorkspace.empty()) {
                if (!root.getCompositorManager2()->hasWorkspaceDefinition(settings.RasterWorkspace))
                    throw std::invalid_argument("Irradiance capture workspace is not loaded");
                native.mRasterParams.mWorkspaceName=settings.RasterWorkspace;
                native.mRasterParams.mCameraNear=settings.CaptureNear;
                native.mRasterParams.mCameraFar=settings.CaptureFar;
            }
            Ogre::uint32 width=0,height=0;
            native.getDepthProbeFullResolution(width,height);
            const auto limit=caps->getMaximumResolution2D();
            if (limit && (width>limit || height>limit))
                throw std::invalid_argument("Irradiance field atlas exceeds device limits");
            const auto vec=[](LightVector3 v) { return Ogre::Vector3(v.X,v.Y,v.Z); };
            auto field=MakeUnique<Ogre::IrradianceField>(&root,scene);
            field->initialize(native,vec(settings.Origin),vec(settings.Size),lighting);
            field->update(native.getTotalNumProbes());
            return field;
        }
    }
    OgreGlobalIlluminationSystem::OgreGlobalIlluminationSystem(OgreSceneManager& scene) : m_Scene(scene) {}
    OgreGlobalIlluminationSystem::~OgreGlobalIlluminationSystem() { Clear(); }
    void OgreGlobalIlluminationSystem::BuildInstantRadiosity(const InstantRadiositySettings& s)
    {
        ValidateInstantRadiosity(s);
        auto* scene = m_Scene.GetOgreSceneManager();
        if (!scene->getForwardPlus()) throw std::logic_error("Instant Radiosity requires Forward+ lighting");
        // Ogre ignores existing VPLs when tracing a new radiosity build.
        // Keep the previous solution until the replacement has built.
        auto next = MakeUnique<Ogre::InstantRadiosity>(scene,Ogre::Root::getSingleton().getHlmsManager());
        next->mNumRays = s.Rays; next->mNumRayBounces = s.Bounces;
        next->mCellSize = s.CellSize; next->mVplPowerBoost = s.PowerBoost;
        next->mVplMaxRange = s.MaxRange; next->mSurvivingRayFraction = s.SurvivingRayFraction;
        next->mVisibilityMask = s.VisibilityMask; next->mLightMask = s.LightMask;
        next->mFirstRq = s.FirstRenderQueue; next->mLastRq = s.LastRenderQueue;
        next->setUseIrradianceVolume(false); next->setUseTextures(s.UseTextures);
        scene->updateSceneGraph();
        try { next->build(); }
        catch (...) { next->clear(); throw; }
        Clear();
        m_Settings = s; m_Native = std::move(next); m_Mode=GlobalIlluminationMode::InstantRadiosity; RestoreForwardState();
    }
    void OgreGlobalIlluminationSystem::BuildIrradianceVolume(const IrradianceVolumeSettings& s)
    {
        ValidateIrradianceVolume(s);
        auto* scene=m_Scene.GetOgreSceneManager(); auto* hlms=Ogre::Root::getSingleton().getHlmsManager();
        auto rays=MakeUnique<Ogre::InstantRadiosity>(scene,hlms);
        const auto& r=s.Radiosity;
        rays->mNumRays=r.Rays; rays->mNumRayBounces=r.Bounces; rays->mCellSize=r.CellSize;
        rays->mVplPowerBoost=r.PowerBoost; rays->mVplMaxRange=r.MaxRange; rays->mSurvivingRayFraction=r.SurvivingRayFraction;
        rays->mVisibilityMask=r.VisibilityMask; rays->mLightMask=r.LightMask; rays->mFirstRq=r.FirstRenderQueue; rays->mLastRq=r.LastRenderQueue;
        rays->setUseIrradianceVolume(true); rays->setUseTextures(r.UseTextures);
        auto volume=MakeUnique<Ogre::IrradianceVolume>(hlms);
        scene->updateSceneGraph();
        try
        {
            rays->build();
            Ogre::Vector3 cell(s.CellSize.X,s.CellSize.Y,s.CellSize.Z), origin;
            Ogre::Real maxPower=0; Ogre::uint32 x=0,y=0,z=0;
            rays->suggestIrradianceVolumeParameters(cell,origin,maxPower,x,y,z);
            if (!x || !y || !z || x>256 || y>128 || z>256 || std::uint64_t(x)*y*z>1048576 ||
                !std::isfinite(maxPower) || maxPower<=0 || !std::isfinite(origin.x) || !std::isfinite(origin.y) || !std::isfinite(origin.z))
                throw std::runtime_error("Empty or oversized irradiance volume; adjust lighting or cell size");
            volume->createIrradianceVolumeTexture(x,y,z);
            rays->fillIrradianceVolume(volume.get(),cell,origin,maxPower,s.FadeAttenuation);
            volume->setPowerScale(s.Power);
        }
        catch (...) { rays->clear(); throw; }
        Clear();
        m_Settings=r; m_VolumeSettings=s; m_Native=std::move(rays); m_Volume=std::move(volume);
        m_Mode=GlobalIlluminationMode::IrradianceVolume;
    }
    Owner<Ogre::IrradianceField> OgreGlobalIlluminationSystem::PrepareRasterField(
        const IrradianceFieldSettings& settings,Ogre::VctLighting* lighting)
    {
        auto* scene=m_Scene.GetOgreSceneManager();
        auto* materials=m_Scene.GetOgreMaterialSystem();
        auto* pbs=materials->GetOgrePBS();
        auto* volume=pbs->getIrradianceVolume();
        auto* voxels=pbs->getVctLighting();
        auto* field=pbs->getIrradianceField();
        auto* forward=scene->getForwardPlus();
        if (forward && UsesVirtualLights()) forward->setEnableVpls(false);
        materials->BindGlobalIllumination(nullptr,nullptr,nullptr);
        const auto restore=[&] {
            RestoreForwardState();
            materials->BindGlobalIllumination(volume,voxels,field);
        };
        try {
            auto next=PrepareField(scene,settings,lighting);
            restore();
            return next;
        } catch (...) { restore(); throw; }
    }
    void OgreGlobalIlluminationSystem::BuildRasterIrradianceField(const IrradianceFieldSettings& s)
    {
        ValidateIrradianceField(s);
        if (s.RasterWorkspace.empty()) throw std::invalid_argument("Raster capture workspace required");
        auto settings=s;
        auto field=PrepareRasterField(settings,nullptr);
        Clear();
        m_Field=std::move(field);
        m_FieldSettings=std::move(settings);
        m_Mode=GlobalIlluminationMode::IrradianceField;
    }
    void OgreGlobalIlluminationSystem::InvalidateIrradianceField()
    {
        if (!m_Field) throw std::logic_error("Irradiance field has not been built");
        m_Field->reset();
    }
    void OgreGlobalIlluminationSystem::BuildVoxelConeTracing(const VoxelConeTracingSettings& s)
    {
        ValidateVoxelConeTracing(s);
        auto& root=Ogre::Root::getSingleton(); auto* rs=root.getRenderSystem();
        if (!rs || !rs->getCapabilities()->hasCapability(Ogre::RSC_COMPUTE_PROGRAM)) throw std::logic_error("VCT requires GPU compute support");
        for (auto h:s.Items) if (!m_Scene.RequireItem(h)->getParentSceneNode()) throw std::invalid_argument("Voxel item must be attached to a scene node");
        auto settings=s;
        auto fieldSettings=s.Field;
        auto* scene=m_Scene.GetOgreSceneManager(); scene->updateSceneGraph();
        auto voxelizer=MakeUnique<Ogre::VctVoxelizer>(Ogre::Id::generateNewId<Ogre::VctVoxelizer>(),rs,root.getHlmsManager(),false);
        voxelizer->setResolution(s.Resolution,s.Resolution,s.Resolution);
        for (auto h:s.Items) voxelizer->addItem(m_Scene.RequireItem(h),s.CompressGeometry);
        auto vec=[](LightVector3 v){return Ogre::Vector3(v.X,v.Y,v.Z);};
        voxelizer->setRegionToVoxelize(s.AutoRegion,Ogre::Aabb(vec(s.RegionCenter),vec(s.RegionHalfSize)));
        voxelizer->autoCalculateRegion(); voxelizer->dividideOctants(1,1,1); voxelizer->build(scene);
        auto lighting=MakeUnique<Ogre::VctLighting>(Ogre::Id::generateNewId<Ogre::VctLighting>(),voxelizer.get(),s.Anisotropic);
        lighting->setAllowMultipleBounces(s.Bounces>0);
        lighting->setAmbient(Ogre::ColourValue(s.SkyColor.R,s.SkyColor.G,s.SkyColor.B),Ogre::ColourValue(s.GroundColor.R,s.GroundColor.G,s.GroundColor.B));
        lighting->mMultiplier=s.Power; lighting->update(scene,s.Bounces,s.ThinWallCounter);
        Owner<Ogre::IrradianceField> field;
        if (s.Field) {
            if (s.Field->RasterWorkspace.empty()) field=PrepareField(scene,*s.Field,lighting.get());
            else field=PrepareRasterField(*s.Field,lighting.get());
        }
        Clear();
        m_FieldSettings=std::move(fieldSettings);
        m_VoxelSettings=std::move(settings); m_Voxelizer=std::move(voxelizer); m_VoxelLighting=std::move(lighting); m_Field=std::move(field);
        m_Mode=GlobalIlluminationMode::VoxelConeTracing;
    }
    void OgreGlobalIlluminationSystem::UpdateVoxelLighting()
    {
        if (!m_VoxelLighting) throw std::logic_error("VCT has not been built");
        auto* scene=m_Scene.GetOgreSceneManager(); scene->updateSceneGraph();
        try { m_VoxelLighting->update(scene,m_VoxelSettings.Bounces,m_VoxelSettings.ThinWallCounter); if (m_Field) m_Field->reset(); }
        catch (...) { Clear(); throw; }
    }
    void OgreGlobalIlluminationSystem::UpdateIrradianceField(std::uint32_t probes)
    {
        if (!probes || probes>1024) throw std::invalid_argument("Invalid irradiance update budget");
        if (!m_Field) throw std::logic_error("Irradiance field has not been built");
        auto* materials=m_Scene.GetOgreMaterialSystem();
        if (m_FieldSettings && !m_FieldSettings->RasterWorkspace.empty())
            materials->UnbindGlobalIllumination(nullptr,nullptr,m_Field.get());
        try { m_Field->update(probes); } catch (...) { Clear(); throw; }
    }
    void OgreGlobalIlluminationSystem::Rebuild()
    {
        switch (m_Mode)
        {
        case GlobalIlluminationMode::InstantRadiosity: { auto s=m_Settings; BuildInstantRadiosity(s); break; }
        case GlobalIlluminationMode::IrradianceVolume: { auto s=m_VolumeSettings; BuildIrradianceVolume(s); break; }
        case GlobalIlluminationMode::VoxelConeTracing: { auto s=m_VoxelSettings; BuildVoxelConeTracing(s); break; }
        case GlobalIlluminationMode::IrradianceField: { auto s=*m_FieldSettings; BuildRasterIrradianceField(s); break; }
        default: throw std::logic_error("GI has not been built");
        }
    }
    void OgreGlobalIlluminationSystem::SetPower(float power)
    {
        if (!std::isfinite(power) || power<0) throw std::invalid_argument("Invalid GI power");
        switch (m_Mode)
        {
        case GlobalIlluminationMode::InstantRadiosity: m_Native->mVplPowerBoost=power; m_Native->updateExistingVpls(); m_Settings.PowerBoost=power; break;
        case GlobalIlluminationMode::IrradianceVolume: m_Volume->setPowerScale(power); m_VolumeSettings.Power=power; break;
        case GlobalIlluminationMode::VoxelConeTracing:
            if (power<=0) throw std::invalid_argument("VCT power must be positive; clear GI to disable it");
            m_VoxelLighting->mMultiplier=power; m_VoxelSettings.Power=power; break;
        default: throw std::logic_error("GI has not been built");
        }
    }
    void OgreGlobalIlluminationSystem::Clear()
    {
        m_Scene.GetOgreMaterialSystem()->UnbindGlobalIllumination(m_Volume.get(),m_VoxelLighting.get(),m_Field.get());
        m_Field.reset(); m_FieldSettings.reset(); m_VoxelLighting.reset(); m_Voxelizer.reset(); m_Volume.reset();
        if (m_Native) { m_Native->clear(); m_Native.reset(); }
        m_VoxelSettings.Items.clear(); m_Mode=GlobalIlluminationMode::None; RestoreForwardState();
    }
    void OgreGlobalIlluminationSystem::RestoreForwardState()
    { if (auto* forward=m_Scene.GetOgreSceneManager()->getForwardPlus()) forward->setEnableVpls(UsesVirtualLights()); }
    void OgreGlobalIlluminationSystem::PrepareFrame()
    {
        if (m_FieldSettings && m_FieldSettings->ProbesPerFrame)
            UpdateIrradianceField(m_FieldSettings->ProbesPerFrame);
        Bind();
    }
    void OgreGlobalIlluminationSystem::Bind()
    {
        m_Scene.GetOgreMaterialSystem()->BindGlobalIllumination(m_Volume.get(),m_VoxelLighting.get(),m_Field.get());
    }
    void OgreGlobalIlluminationSystem::BeforeDestroyItem(SceneItemHandle h)
    { if (m_Mode==GlobalIlluminationMode::VoxelConeTracing && std::find(m_VoxelSettings.Items.begin(),m_VoxelSettings.Items.end(),h)!=m_VoxelSettings.Items.end()) Clear(); }
}
