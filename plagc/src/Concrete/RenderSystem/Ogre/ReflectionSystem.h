#pragma once
#include "Contracts/RenderSystem/ReflectionSystem.h"
#include "Core/Core.h"
#include <unordered_map>
#include <unordered_set>
namespace Ogre { class CubemapProbe; class ParallaxCorrectedCubemapBase; class Camera; class PlanarReflections; class PlanarReflectionActor; }
namespace plagc
{
    class OgreSceneManager;
    class OgreMaterialSystem;

    class OgreReflectionProbe final : public ReflectionProbe
    {
    public:

        const std::string& GetName() const noexcept override { return m_Name; }        
        ReflectionProbeSettings GetSettings() const override { return m_Settings; }        
        void SetSettings(const ReflectionProbeSettings&) override;
        void SetEnabled(bool) override;        
        void RequestUpdate() override;
    
    private:
        
        friend class OgreReflectionSystem;
        std::string m_Name;
        ReflectionProbeSettings m_Settings;        
        Ogre::CubemapProbe* m_Native = nullptr;

    };

    class OgrePlanarReflection final : public PlanarReflection
    {
    public:

        const std::string& GetName() const noexcept override { return m_Name; }        
        PlanarReflectionSettings GetSettings() const override { return m_Settings; }       
        void SetSettings(const PlanarReflectionSettings&) override;

    private:
        
        friend class OgreReflectionSystem;        
        std::string m_Name;        
        PlanarReflectionSettings m_Settings;
        Ogre::PlanarReflectionActor* m_Actor = nullptr;

    };

    class OgreReflectionSystem final : public ReflectionSystem
    {
    public:
        
        explicit OgreReflectionSystem(OgreSceneManager& scene);
        ~OgreReflectionSystem() override;
        
        void ConfigurePlanar(const PlanarCaptureSettings&) override;
        void ClearPlanar() override;
        
        PlanarReflection& CreatePlanar(ScenePlanarReflectionHandle,const std::string&,const PlanarReflectionSettings&) override;
        PlanarReflection& GetPlanar(ScenePlanarReflectionHandle) override;
        
        void DestroyPlanar(ScenePlanarReflectionHandle) override;
        void SetPlanarReceiver(SceneItemHandle,std::uint32_t,LightVector3,LightVector3,bool) override;
        void BeforeDestroyItem(SceneItemHandle);
        
        Ogre::PlanarReflections* GetPlanarNative() const noexcept { return m_Planar.get(); }
        
        void Configure(const ReflectionSettings&) override;
        void Clear() override;
        bool IsConfigured() const noexcept override { return bool(m_Native); }
        
        ReflectionProbe& CreateProbe(SceneReflectionProbeHandle,const std::string&,const ReflectionProbeSettings&) override;
        ReflectionProbe& GetProbe(SceneReflectionProbeHandle) override;
        
        void DestroyProbe(SceneReflectionProbeHandle) override;
        void AssignMaterialProbe(PBSMaterialHandle, SceneReflectionProbeHandle) override;
        void ClearMaterialProbe(PBSMaterialHandle) override;
        // Called only at frame boundaries, by the shared MaterialSystem.
        bool HasMaterialAssignment(MaterialHandle h) const { return m_Assignments.contains(h); }
        void BindForScene(OgreSceneManager*);
        void PrepareFrame(OgreSceneManager* scene, Ogre::Camera* camera);

    private:
        
        void DestroyNative();
        Owner<Ogre::PlanarReflections> m_Planar;
        std::string m_PlanarCapture;
        std::unordered_map<ScenePlanarReflectionHandle,Owner<OgrePlanarReflection>> m_Planars;
        std::unordered_set<ScenePlanarReflectionHandle> m_UsedPlanars;
        std::unordered_map<SceneItemHandle,std::unordered_set<std::uint32_t>> m_PlanarReceivers;
        
        void RemoveCaptureDefinition();
        std::string m_OwnedCapture;
        
        OgreSceneManager& m_Scene;
        Owner<Ogre::ParallaxCorrectedCubemapBase> m_Native;        
        // Store identities only; materials may be destroyed before probes.

        std::unordered_map<MaterialHandle,SceneReflectionProbeHandle> m_Assignments;
        
        void ApplyAssignments(bool active);
        void DetachAssignment(MaterialHandle, SceneReflectionProbeHandle);
        
        ReflectionSettings m_Settings;
        
        std::unordered_map<SceneReflectionProbeHandle, Owner<OgreReflectionProbe>> m_Probes;
        std::unordered_set<SceneReflectionProbeHandle> m_UsedHandles;
    };
}
