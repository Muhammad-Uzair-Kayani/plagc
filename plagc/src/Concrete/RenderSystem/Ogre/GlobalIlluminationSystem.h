#pragma once
#include "Contracts/RenderSystem/GlobalIlluminationSystem.h"
#include "Core/Core.h"
namespace Ogre { class InstantRadiosity; class IrradianceVolume; class VctVoxelizer; class VctLighting; class IrradianceField; }
namespace plagc
{
    class OgreSceneManager;
    class OgreGlobalIlluminationSystem final : public GlobalIlluminationSystem
    {
    public:
        explicit OgreGlobalIlluminationSystem(OgreSceneManager& scene);
        ~OgreGlobalIlluminationSystem() override;
        
        void BuildInstantRadiosity(const InstantRadiositySettings&) override;
        void BuildIrradianceVolume(const IrradianceVolumeSettings&) override;
        void BuildRasterIrradianceField(const IrradianceFieldSettings&) override;
        void InvalidateIrradianceField() override;
        void BuildVoxelConeTracing(const VoxelConeTracingSettings&) override;
        void UpdateVoxelLighting() override;
        void UpdateIrradianceField(std::uint32_t probes) override;
        
        GlobalIlluminationMode GetMode() const noexcept override { return m_Mode; }
        
        void Rebuild() override;
        void SetPower(float) override;
        void Clear() override;
        bool IsBuilt() const noexcept override { return m_Mode != GlobalIlluminationMode::None; }
        
        InstantRadiositySettings GetSettings() const override { return m_Settings; }
        
        void RestoreForwardState();
        void PrepareFrame();
        void Bind();
        void BeforeDestroyItem(SceneItemHandle);
        
        bool UsesVirtualLights() const noexcept { return m_Mode == GlobalIlluminationMode::InstantRadiosity; }
    private:
        
        Owner<Ogre::IrradianceField> PrepareRasterField(const IrradianceFieldSettings&,Ogre::VctLighting*);
        OgreSceneManager& m_Scene;
        Owner<Ogre::InstantRadiosity> m_Native;
        Owner<Ogre::IrradianceVolume> m_Volume;
        Owner<Ogre::VctVoxelizer> m_Voxelizer;
        Owner<Ogre::VctLighting> m_VoxelLighting;
        Owner<Ogre::IrradianceField> m_Field;
        
        GlobalIlluminationMode m_Mode = GlobalIlluminationMode::None;
        InstantRadiositySettings m_Settings;
        IrradianceVolumeSettings m_VolumeSettings;
        
        VoxelConeTracingSettings m_VoxelSettings;
        std::optional<IrradianceFieldSettings> m_FieldSettings;
    };
}
