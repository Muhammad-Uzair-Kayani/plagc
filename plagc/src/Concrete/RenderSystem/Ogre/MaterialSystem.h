
#pragma once

#include "Contracts/RenderSystem/MaterialSystem.h"
#include "Contracts/RenderSystem/Shadow.h"

#include <OgreHlmsManager.h>
#include <OgreHlmsUnlit.h>
#include <OgreHlmsPbs.h>

#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace Ogre { class ParallaxCorrectedCubemapBase; class Camera; class IrradianceVolume; class VctLighting; class IrradianceField; }
namespace plagc
{
    class OgreReflectionSystem;
    class OgreSceneManager;
	class OgreMaterialSystem : public MaterialSystem
	{
	public:
		void InitializeBackend(const std::string& hlmsPath) override;
    private:
        friend class MaterialSystem;
        OgreMaterialSystem() = default;
    public:
		~OgreMaterialSystem() override;

		MaterialHandle RegisterMaterial(
			MaterialHandle handle,
			MaterialType type,
			const std::string& name
		) override;

        MaterialHandle RegisterTypedMaterial(MaterialHandle handle, MaterialType type, const std::string& name) override;

        MaterialHandle CloneTypedMaterial(MaterialHandle source, MaterialHandle destination, MaterialType type, const std::string& name) override;
		MaterialHandle GetMaterial(
			const std::string& name
		) const override;

		void DestroyMaterial(
			MaterialHandle material
		) override;

        Material* GetMaterial(MaterialHandle handle) const override;

        void SetAreaLightShading(const AreaLightShadingSettings&) override;
        void EnsureLtcResources();
        void BindAreaLightMask(Ogre::TextureGpu&, bool replacing);
        void UnbindAreaLightMask() noexcept;
        // Backend-only: Renderer coordinates shadow settings with its workspace.
        void ApplyShadowSettings(const ShadowSettings& settings);
        void ClaimReflectionSystem(OgreReflectionSystem&);
        void ReleaseReflectionSystem(OgreReflectionSystem&);
        void BindReflectionSystem(Ogre::ParallaxCorrectedCubemapBase*);
        void PrepareReflectionFrame(OgreSceneManager*, Ogre::Camera*);
        void BindSceneEffects(OgreSceneManager*, Ogre::Camera*);
        Ogre::HlmsPbs* GetOgrePBS() const noexcept { return m_HlmsPbs; }
        void BindGlobalIllumination(Ogre::IrradianceVolume*, Ogre::VctLighting*, Ogre::IrradianceField*);
        void UnbindGlobalIllumination(Ogre::IrradianceVolume*, Ogre::VctLighting*, Ogre::IrradianceField*);

	private:
        MaterialHandle LoadTypedMaterialJSON(MaterialHandle,MaterialType,const std::string&,const std::string&,const std::string&) override;
        void SaveMaterialJSON(MaterialHandle,const std::string&) override;
        MaterialHandle RegisterMaterialImpl(MaterialHandle handle, MaterialType type, const std::string& name);
        std::unordered_set<MaterialHandle> m_UsedTypedHandles;
		struct MaterialRecord
		{
			MaterialType Type;
			std::string Name;
            Owner<Material> Wrapper;
			Ogre::HlmsDatablock* Datablock = nullptr;
		};

		MaterialRecord& Require(
			MaterialHandle material
		);

		const MaterialRecord& Require(
			MaterialHandle material
		) const;

	private:
        bool m_LtcLoaded = false;
        std::size_t m_AreaMaskUsers = 0;
        Ogre::TextureGpu* m_AreaMaskPool = nullptr; // TextureGpuManager owns it.
        OgreReflectionSystem* m_ReflectionOwner = nullptr;
		Ogre::HlmsManager* m_HlmsManager = nullptr;
		Ogre::HlmsPbs* m_HlmsPbs = nullptr;
		Ogre::HlmsUnlit* m_HlmsUnlit = nullptr;

		std::unordered_map<
			MaterialHandle,
			MaterialRecord
		> m_Materials;

		std::unordered_map<
			std::string,
			MaterialHandle
		> m_MaterialsByName;

	};
}
