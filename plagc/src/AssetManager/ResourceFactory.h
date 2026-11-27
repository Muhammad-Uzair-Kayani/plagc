#pragma once
#include "ECS/ResourceComponents.h"
#include "ECS/World.h"

#include <string>
#include <unordered_set>

namespace plagc
{
	class ResourceFactory
	{
	public:
		explicit ResourceFactory(RenderFrameBuffer& writeFrame);
		~ResourceFactory() = default;

		ResourceFactory(const ResourceFactory&) = delete;
		ResourceFactory& operator=(const ResourceFactory&) = delete;

		// Rebind to the active write buffer after PingPongBuffer swaps
		void SetWriteFrame(RenderFrameBuffer& writeFrame) { m_WriteFrame = &writeFrame; }

		// --- 1. Low-Level Asset Creation ---
		void AddResourceLocation(const std::string& path, const std::string& group = "General", bool recursive = false);

		ResourceHandle CreateMesh(const std::string& name, const std::string& group = "General");
		ResourceHandle CreateTexture(const std::string& name, const std::string& group = "General", TextureUsage usage = TextureUsage::ColorSRGB);

		MaterialHandle CreateMaterial(MaterialType type, const std::string& name);
		void SetMaterialColor(MaterialHandle material, const MaterialColor& color);
		void SetMaterialTexture(MaterialHandle material, MaterialTexture slot, const std::string& filename);
		void SetMaterialRoughness(MaterialHandle material, float roughness);
		void SetMaterialMetalness(MaterialHandle material, float metalness);
		void SetMaterialReceiveShadows(MaterialHandle material, bool enabled);

		// --- 2. Predefined Asset Recipes ---
		MaterialHandle CreatePBRMaterial(
			const std::string& name,
			const std::string& albedoTex,
			const std::string& normalTex = "",
			const std::string& roughnessTex = "",
			float roughness = 0.5f,
			float metalness = 0.0f
		);

		MaterialHandle CreateUnlitMaterial(const std::string& name, const MaterialColor& color);

		// --- 3. Entity Prefab Builders ---
		Entity CreateMeshEntity(
			World& world,
			const std::string& entityName,
			ResourceHandle mesh,
			MaterialHandle material,
			bool castShadows = true
		);

		Entity CreatePointLightEntity(
			World& world,
			const std::string& entityName,
			const LightColor& color = { 1.0f, 1.0f, 1.0f },
			float power = 1.0f,
			float range = 50.0f
		);

		Entity CreateDirectionalLightEntity(
			World& world,
			const std::string& entityName,
			const LightColor& color = { 1.0f, 1.0f, 1.0f },
			float power = 3.0f
		);

		Entity CreateCameraEntity(
			World& world,
			const std::string& entityName,
			float fovYDegrees = 60.0f,
			float nearClip = 0.1f,
			float farClip = 1000.0f,
			bool isPrimary = true
		);

	private:

		RenderFrameBuffer* m_WriteFrame = nullptr;
		std::unordered_set<ResourceHandle> m_RequestedResources;
		std::unordered_set<MaterialHandle> m_CreatedMaterials;
	};
}
