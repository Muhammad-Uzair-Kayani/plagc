#include "pch.h"
#include "MaterialSystem.h"
#include "Material.h"
#include "AssetManager/AssetHandle.h"

#include <OgreRoot.h>
#include <OgreRenderSystem.h>
#include <OgreArchiveManager.h>
#include <OgreHlms.h>
#include <OgreHlmsDatablock.h>
#include <OgreHlmsPbsDatablock.h>
#include <OgreHlmsUnlitDatablock.h>

#include <filesystem>
#include <stdexcept>
#include <utility>

namespace plagc
{
	OgreMaterialSystem::OgreMaterialSystem(const std::string& hlmsPath)
	{
		namespace fs = std::filesystem;

		Ogre::Root& root = Ogre::Root::getSingleton();
		if (!root.getRenderSystem())
			throw std::runtime_error("Ogre RenderSystem must be selected first");

		m_HlmsManager = root.getHlmsManager();
		Ogre::ArchiveManager& archiveManager = Ogre::ArchiveManager::getSingleton();
		
		const fs::path mediaPath = fs::absolute(hlmsPath).lexically_normal();

		if (!fs::is_directory(mediaPath / "Hlms"))
			throw std::runtime_error("Invalid HLMS media directory: " + mediaPath.string());

		auto loadArchive = [&](const Ogre::String& folder) -> Ogre::Archive*
			{
				const fs::path fullPath = mediaPath / fs::path(folder);
				if (!fs::is_directory(fullPath))
					throw std::runtime_error("HLMS directory missing: " + fullPath.string());

				return archiveManager.load(fullPath.generic_string(), "FileSystem", true);
			};

		Ogre::String mainFolder;
		Ogre::StringVector libraryFolders;

		if (!m_HlmsManager->getHlms(Ogre::HLMS_UNLIT))
		{
			Ogre::HlmsUnlit::getDefaultPaths(mainFolder, libraryFolders);
			Ogre::Archive* mainArchive = loadArchive(mainFolder);
			Ogre::ArchiveVec libraries;
			for (const auto& folder : libraryFolders)
				libraries.push_back(loadArchive(folder));

			m_HlmsUnlit = OGRE_NEW Ogre::HlmsUnlit(mainArchive, &libraries);
			m_HlmsManager->registerHlms(m_HlmsUnlit);
		}

		if (!m_HlmsManager->getHlms(Ogre::HLMS_PBS))
		{
			Ogre::HlmsPbs::getDefaultPaths(mainFolder, libraryFolders);
			Ogre::Archive* mainArchive = loadArchive(mainFolder);
			Ogre::ArchiveVec libraries;
			for (const auto& folder : libraryFolders)
				libraries.push_back(loadArchive(folder));

			m_HlmsPbs = OGRE_NEW Ogre::HlmsPbs(mainArchive, &libraries);
			m_HlmsManager->registerHlms(m_HlmsPbs);
		}

		// These pointers must also be populated if HLMS providers already existed.
		m_HlmsUnlit = static_cast<Ogre::HlmsUnlit*>(m_HlmsManager->getHlms(Ogre::HLMS_UNLIT));
		m_HlmsPbs = static_cast<Ogre::HlmsPbs*>(m_HlmsManager->getHlms(Ogre::HLMS_PBS));

		CORE_INFO("Ogre Material System Initialized");
		CORE_INFO("HLMS Unlit Registered");
		CORE_INFO("HLMS PBS Registered");
	}

	void OgreMaterialSystem::ApplyShadowSettings(const ShadowSettings& settings)
    {
        Ogre::HlmsPbs::ShadowFilter filter;
        switch (settings.Filter)
        {
        case ShadowFilter::PCF_2x2: filter = Ogre::HlmsPbs::PCF_2x2; break;
        case ShadowFilter::PCF_3x3: filter = Ogre::HlmsPbs::PCF_3x3; break;
        case ShadowFilter::PCF_4x4: filter = Ogre::HlmsPbs::PCF_4x4; break;
        case ShadowFilter::PCF_5x5: filter = Ogre::HlmsPbs::PCF_5x5; break;
        case ShadowFilter::PCF_6x6: filter = Ogre::HlmsPbs::PCF_6x6; break;
        case ShadowFilter::ESM: filter = Ogre::HlmsPbs::ExponentialShadowMaps; break;
        default: throw std::invalid_argument("Unsupported shadow filter");
        }

        const bool esm = settings.Filter == ShadowFilter::ESM;
        m_HlmsPbs->setShadowSettings(filter);
        m_HlmsUnlit->setShadowSettings(esm);
        if (esm)
        {
            m_HlmsPbs->setEsmK(settings.EsmK);
            m_HlmsUnlit->setEsmK(settings.EsmK);
        }
    }

	OgreMaterialSystem::~OgreMaterialSystem()
	{
		// Destroy scene Items before this MaterialSystem; Root must still be alive.
		for (const auto& [handle, material] : m_Materials)
		{
			if (!material.Datablock->getLinkedRenderables().empty())
			{
				CORE_ERROR("Material still in use during shutdown: {}", material.Name);
				continue;
			}

			try
			{
				material.Datablock->getCreator()->destroyDatablock(Ogre::IdString(material.Name));
			}
			catch (const std::exception& e)
			{
				CORE_ERROR("Failed to destroy material {}: {}", material.Name, e.what());
			}
		}
	}

	OgreMaterialSystem::MaterialRecord& OgreMaterialSystem::Require(MaterialHandle handle)
	{
		auto it = m_Materials.find(handle);
		if (it == m_Materials.end())
			throw std::runtime_error("Invalid or destroyed material handle");
		return it->second;
	}

	const OgreMaterialSystem::MaterialRecord& OgreMaterialSystem::Require(MaterialHandle handle) const
	{
		auto it = m_Materials.find(handle);
		if (it == m_Materials.end())
			throw std::runtime_error("Invalid or destroyed material handle");
		return it->second;
	}

	MaterialHandle OgreMaterialSystem::RegisterMaterial(MaterialHandle handle, MaterialType type, const std::string& name)
	{
		if (name.empty())
			throw std::invalid_argument("Material name cannot be empty");
		if (m_MaterialsByName.contains(name))
			throw std::runtime_error("Material already registered: " + name);

		if (handle != MakeAssetHandle(name)) throw std::invalid_argument("Invalid material identity");
		if (m_Materials.contains(handle)) throw std::runtime_error("Material handle collision");
		const Ogre::IdString id(name);
		if (m_HlmsPbs->getDatablock(id) || m_HlmsUnlit->getDatablock(id))
			throw std::runtime_error("Ogre material name already exists: " + name);

		Ogre::Hlms* provider = nullptr;
		switch (type)
		{
		case MaterialType::Unlit: provider = m_HlmsUnlit; break;
		case MaterialType::PBS:   provider = m_HlmsPbs; break;
		default: throw std::invalid_argument("Unsupported material type");
		}

		Ogre::HlmsDatablock* datablock = provider->createDatablock(
			id, name, Ogre::HlmsMacroblock(), Ogre::HlmsBlendblock(), Ogre::HlmsParamVec());

		try
		{
			if (type == MaterialType::Unlit)
			{
				auto& unlit = dynamic_cast<Ogre::HlmsUnlitDatablock&>(*datablock);
				unlit.setUseColour(true);
				unlit.setColour(Ogre::ColourValue::White);
			}
			else
			{
				auto& pbs = dynamic_cast<Ogre::HlmsPbsDatablock&>(*datablock);
				pbs.setWorkflow(Ogre::HlmsPbsDatablock::MetallicWorkflow);
				pbs.setRoughness(0.5f);
				pbs.setMetalness(0.0f);
			}

			m_Materials.emplace(handle, MaterialRecord{ type, name, MakeUnique<OgreMaterial>(type, datablock), datablock });
			try
			{
				m_MaterialsByName.emplace(name, handle);
			}
			catch (...)
			{
				m_Materials.erase(handle);
				throw;
			}

			CORE_INFO("Material registered: {}", name);
			return handle;
		}
		catch (...)
		{
			provider->destroyDatablock(id);
			throw;
		}
	}

	MaterialHandle OgreMaterialSystem::GetMaterial(const std::string& name) const
	{
		auto it = m_MaterialsByName.find(name);
		return it == m_MaterialsByName.end() ? InvalidMaterial : it->second;
	}

	void OgreMaterialSystem::DestroyMaterial(MaterialHandle handle)
	{
		const MaterialRecord& material = Require(handle);
		if (!material.Datablock->getLinkedRenderables().empty())
			throw std::runtime_error("Cannot destroy material while in use: " + material.Name);

		const Ogre::IdString id(material.Name);
		const std::string name = material.Name;
		material.Datablock->getCreator()->destroyDatablock(id);
		m_MaterialsByName.erase(name);
		m_Materials.erase(handle);
		CORE_INFO("Material destroyed: {}", name);
	}

    Material* OgreMaterialSystem::GetMaterial(MaterialHandle handle) const
    {
        auto it = m_Materials.find(handle);
        return it == m_Materials.end() ? nullptr : it->second.Wrapper.get();
    }
}
