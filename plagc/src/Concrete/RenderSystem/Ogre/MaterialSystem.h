
#pragma once

#include "Contracts/RenderSystem/MaterialSystem.h"
#include "Contracts/RenderSystem/Shadow.h"

#include <OgreHlmsManager.h>
#include <OgreHlmsUnlit.h>
#include <OgreHlmsPbs.h>

#include <cstdint>
#include <string>
#include <unordered_map>

namespace plagc
{
	class OgreMaterialSystem : public MaterialSystem
	{
	public:
		OgreMaterialSystem(const std::string& hlmsPath);
		~OgreMaterialSystem() override;

		MaterialHandle RegisterMaterial(
			MaterialHandle handle,
			MaterialType type,
			const std::string& name
		) override;

		MaterialHandle GetMaterial(
			const std::string& name
		) const override;

		void DestroyMaterial(
			MaterialHandle material
		) override;

        Material* GetMaterial(MaterialHandle handle) const override;

        // Backend-only: Renderer coordinates shadow settings with its workspace.
        void ApplyShadowSettings(const ShadowSettings& settings);

	private:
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
