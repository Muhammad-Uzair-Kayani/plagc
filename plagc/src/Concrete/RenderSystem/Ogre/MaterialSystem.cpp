#include "pch.h"
#include "MaterialSystem.h"
#include "Material.h"
#include "ReflectionSystem.h"
#include "GlobalIlluminationSystem.h"
#include "SceneManager.h"
#include "AssetManager/AssetHandle.h"

#include <OgreRoot.h>
#include <OgreRenderSystem.h>
#include <OgreArchiveManager.h>
#include <OgreHlms.h>
#include <OgreHlmsJson.h>
#include <OgreResourceGroupManager.h>
#include <OgreDataStream.h>
#if !OGRE_NO_JSON
#include <rapidjson/document.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>
#endif
#include <OgreHlmsDatablock.h>
#include <OgreHlmsPbsDatablock.h>
#include <OgreHlmsUnlitDatablock.h>
#include <OgreTextureGpu.h>
#include <OgreTextureGpuManager.h>

#include <filesystem>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <utility>

namespace plagc
{
	void OgreMaterialSystem::InitializeBackend(const std::string& hlmsPath)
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

    void OgreMaterialSystem::EnsureLtcResources()
    {
        if (!m_LtcLoaded) { m_HlmsPbs->loadLtcMatrix(); m_LtcLoaded = true; }
    }
    void OgreMaterialSystem::SetAreaLightShading(const AreaLightShadingSettings& s)
    {
        ValidateAreaLightShading(s);
        if (s.LtcLimit) EnsureLtcResources();
        m_HlmsPbs->setAreaLightForwardSettings(s.ApproximateLimit,s.LtcLimit);
    }
    void OgreMaterialSystem::BindAreaLightMask(Ogre::TextureGpu& texture, bool replacing)
    {
        if (!texture.isDataReady() || !texture.hasAutomaticBatching() || !texture.getTexturePool() ||
            texture.getTextureType() != Ogre::TextureTypes::Type2D)
            throw std::invalid_argument("Area light masks require a resident pooled 2D texture");
        auto* pool = texture.getTexturePool()->masterTexture;
        if (!pool || (m_AreaMaskPool && m_AreaMaskPool != pool && (!replacing || m_AreaMaskUsers != 1)))
            throw std::invalid_argument("All area light masks must use the same native texture array");
        if (m_AreaMaskPool != pool) { m_HlmsPbs->setAreaLightMasks(pool); m_AreaMaskPool = pool; }
        if (!replacing) ++m_AreaMaskUsers;
    }

    void OgreMaterialSystem::UnbindAreaLightMask() noexcept
    {
        if (--m_AreaMaskUsers == 0) {
            m_HlmsPbs->setAreaLightMasks(nullptr);
            m_AreaMaskPool = nullptr;
        }
    }

    void OgreMaterialSystem::ClaimReflectionSystem(OgreReflectionSystem& system)
    {
        if (m_ReflectionOwner || m_HlmsPbs->getParallaxCorrectedCubemap())
            throw std::logic_error("Only one configured PCC system is supported in this increment");
        m_ReflectionOwner = &system;
    }
    void OgreMaterialSystem::ReleaseReflectionSystem(OgreReflectionSystem& system)
    { if (m_ReflectionOwner == &system) { BindReflectionSystem(nullptr); m_ReflectionOwner = nullptr; } }
    void OgreMaterialSystem::BindReflectionSystem(Ogre::ParallaxCorrectedCubemapBase* native)
    { if (m_HlmsPbs->getParallaxCorrectedCubemap() != native) m_HlmsPbs->setParallaxCorrectedCubemap(native); }
    void OgreMaterialSystem::PrepareReflectionFrame(OgreSceneManager* scene,Ogre::Camera* camera)
    {
        if (m_ReflectionOwner) m_ReflectionOwner->PrepareFrame(scene,camera);
    }
    void OgreMaterialSystem::BindSceneEffects(OgreSceneManager* scene,Ogre::Camera* camera)
    {
        if (scene && camera && scene->m_GI) scene->m_GI->Bind();
        else BindGlobalIllumination(nullptr,nullptr,nullptr);
        if (m_ReflectionOwner) m_ReflectionOwner->BindForScene(scene);
        m_HlmsPbs->setPlanarReflections(scene && scene->m_Reflections ? scene->m_Reflections->GetPlanarNative() : nullptr);
    }
    void OgreMaterialSystem::BindGlobalIllumination(Ogre::IrradianceVolume* volume,Ogre::VctLighting* vct,Ogre::IrradianceField* field)
    {
        if (m_HlmsPbs->getIrradianceVolume()!=volume) m_HlmsPbs->setIrradianceVolume(volume);
        if (m_HlmsPbs->getVctLighting()!=vct) m_HlmsPbs->setVctLighting(vct);
        if (m_HlmsPbs->getIrradianceField()!=field) m_HlmsPbs->setIrradianceField(field);
    }
    void OgreMaterialSystem::UnbindGlobalIllumination(Ogre::IrradianceVolume* volume,Ogre::VctLighting* vct,Ogre::IrradianceField* field)
    {
        if (field && m_HlmsPbs->getIrradianceField()==field) m_HlmsPbs->setIrradianceField(nullptr);
        if (volume && m_HlmsPbs->getIrradianceVolume()==volume) m_HlmsPbs->setIrradianceVolume(nullptr);
        if (vct && m_HlmsPbs->getVctLighting()==vct) m_HlmsPbs->setVctLighting(nullptr);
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
        m_HlmsPbs->setDebugPssmSplits(settings.DebugPssmSplits);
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
        if (handle != MakeAssetHandle(name) || m_UsedTypedHandles.contains(handle)) throw std::invalid_argument("Invalid legacy material identity");
        return RegisterMaterialImpl(handle,type,name);
    }
    MaterialHandle OgreMaterialSystem::RegisterTypedMaterial(MaterialHandle handle, MaterialType type, const std::string& name)
    {
        if (!handle || m_Materials.contains(handle) || !m_UsedTypedHandles.insert(handle).second) throw std::invalid_argument("Invalid or reused typed material identity");
        return RegisterMaterialImpl(handle,type,name);
    }
    MaterialHandle OgreMaterialSystem::RegisterMaterialImpl(MaterialHandle handle, MaterialType type, const std::string& name)
    {
		if (name.empty())
			throw std::invalid_argument("Material name cannot be empty");
		if (m_MaterialsByName.contains(name))
			throw std::runtime_error("Material already registered: " + name);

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

			Owner<Material> wrapper;
            if (type == MaterialType::PBS) wrapper = MakeUnique<OgrePBSMaterial>(datablock);
            else wrapper = MakeUnique<OgreUnlitMaterial>(datablock);
            m_Materials.emplace(handle, MaterialRecord{ type, name, std::move(wrapper), datablock });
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
        if (m_ReflectionOwner && m_ReflectionOwner->HasMaterialAssignment(handle))
            throw std::logic_error("Clear manual reflection assignment before destroying material");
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
    MaterialHandle OgreMaterialSystem::CloneTypedMaterial(MaterialHandle source, MaterialHandle destination, MaterialType type, const std::string& name)
    {
        const auto& original = Require(source);
        if (original.Type != type || !destination || name.empty() || m_Materials.contains(destination) ||
            m_MaterialsByName.contains(name) || !m_UsedTypedHandles.insert(destination).second)
            throw std::invalid_argument("Invalid material clone request");
        const Ogre::IdString id(name);
        if (m_HlmsPbs->getDatablock(id) || m_HlmsUnlit->getDatablock(id))
            throw std::invalid_argument("Native material name already exists");
        if (type == MaterialType::PBS && ((m_ReflectionOwner && m_ReflectionOwner->HasMaterialAssignment(source)) ||
            static_cast<Ogre::HlmsPbsDatablock*>(original.Datablock)->getCubemapProbe()))
            throw std::logic_error("Clear the manual reflection assignment before cloning");
        auto* provider = original.Datablock->getCreator();
        auto* native = original.Datablock->clone(name);
        if (!native) throw std::runtime_error("Native material cloning failed");
        try {
            Owner<Material> wrapper;
            if (type == MaterialType::PBS) wrapper = MakeUnique<OgrePBSMaterial>(native);
            else wrapper = MakeUnique<OgreUnlitMaterial>(native);
            m_Materials.emplace(destination, MaterialRecord{type,name,std::move(wrapper),native});
            try { m_MaterialsByName.emplace(name,destination); }
            catch (...) { m_Materials.erase(destination); throw; }
        } catch (...) { provider->destroyDatablock(id); throw; }
        return destination;
    }
    MaterialHandle OgreMaterialSystem::LoadTypedMaterialJSON(MaterialHandle handle,MaterialType type,
        const std::string& name,const std::string& file,const std::string& group)
    {
#if OGRE_NO_JSON
        throw std::runtime_error("Ogre was built without HLMS JSON");
#else
        if (!handle || name.empty() || file.empty() || group.empty() || m_Materials.contains(handle) ||
            m_MaterialsByName.contains(name) || !m_UsedTypedHandles.insert(handle).second)
            throw std::invalid_argument("Invalid material JSON load request");
        if (type!=MaterialType::PBS && type!=MaterialType::Unlit) throw std::invalid_argument("Unsupported material type");
        const Ogre::IdString id(name);
        if (m_HlmsManager->getDatablockNoDefault(id)) throw std::invalid_argument("Native material name already exists");
        Ogre::Hlms* provider = type==MaterialType::PBS ? static_cast<Ogre::Hlms*>(m_HlmsPbs) : m_HlmsUnlit;
        auto source=Ogre::ResourceGroupManager::getSingleton().openResource(file,group);
        const auto contents=source->getAsString();
        rapidjson::Document json;
        json.Parse(contents.data(),contents.size());
        if (json.HasParseError() || !json.IsObject()) throw std::invalid_argument("Invalid Ogre HLMS JSON");
        const char* kind = type==MaterialType::PBS ? "pbs" : "unlit";
        const auto section=json.FindMember(kind);
        if (section==json.MemberEnd() || !section->value.IsObject() || section->value.MemberCount()!=1 ||
            !section->value.MemberBegin()->value.IsObject())
            throw std::invalid_argument("Expected one native material in the requested HLMS section");

        // Restrict the native load to the selected material and its state blocks.
        rapidjson::Document selected(rapidjson::kObjectType);
        auto& alloc=selected.GetAllocator();
        for (const char* key : {"samplers","macroblocks","blendblocks"}) {
            auto block=json.FindMember(key);
            if (block!=json.MemberEnd())
                selected.AddMember(rapidjson::Value(key,alloc),rapidjson::Value(block->value,alloc),alloc);
        }
        if (name.size()>std::numeric_limits<rapidjson::SizeType>::max())
            throw std::invalid_argument("Material name is too long");
        rapidjson::Value materials(rapidjson::kObjectType);
        materials.AddMember(rapidjson::Value(name.data(),static_cast<rapidjson::SizeType>(name.size()),alloc),
            rapidjson::Value(section->value.MemberBegin()->value,alloc),alloc);
        selected.AddMember(rapidjson::Value(kind,alloc),materials,alloc);
        rapidjson::StringBuffer text;
        rapidjson::Writer<rapidjson::StringBuffer> writer(text);
        selected.Accept(writer);

        try {
            Ogre::HlmsJson(m_HlmsManager,nullptr).loadMaterials(file,group,text.GetString(),"");
            auto* datablock=provider->getDatablock(id);
            if (!datablock) throw std::runtime_error("Ogre did not create the requested material");
            Owner<Material> wrapper;
            if (type==MaterialType::PBS) wrapper=MakeUnique<OgrePBSMaterial>(datablock);
            else wrapper=MakeUnique<OgreUnlitMaterial>(datablock);
            m_Materials.emplace(handle,MaterialRecord{type,name,std::move(wrapper),datablock});
            try { m_MaterialsByName.emplace(name,handle); }
            catch (...) { m_Materials.erase(handle); throw; }
        } catch (...) {
            if (provider->getDatablock(id)) provider->destroyDatablock(id);
            throw;
        }
        return handle;
#endif
    }

    void OgreMaterialSystem::SaveMaterialJSON(MaterialHandle handle,const std::string& file)
    {
#if OGRE_NO_JSON
        throw std::runtime_error("Ogre was built without HLMS JSON");
#else
        const auto& material=Require(handle);
        if (file.empty()) throw std::invalid_argument("Empty material JSON path");
        if (material.Type==MaterialType::PBS &&
            ((m_ReflectionOwner && m_ReflectionOwner->HasMaterialAssignment(handle)) ||
             static_cast<Ogre::HlmsPbsDatablock*>(material.Datablock)->getCubemapProbe()))
            throw std::logic_error("Clear the live reflection probe binding before exporting the material");
        Ogre::String text;
        Ogre::HlmsJson(m_HlmsManager,nullptr).saveMaterial(material.Datablock,text,"");
        if (text.empty()) throw std::runtime_error("Ogre returned empty material JSON");
        std::ofstream output(std::filesystem::path(file),std::ios::binary|std::ios::trunc);
        output.write(text.data(),static_cast<std::streamsize>(text.size()));
        output.close();
        if (!output) throw std::runtime_error("Could not write material JSON");
#endif
    }
}
