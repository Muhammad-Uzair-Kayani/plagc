#pragma once

#include "Contracts/RenderSystem/ResourceManager.h"
#include "Contracts/RenderSystem/MaterialSystem.h"
#include "PingPong/RenderFrame.h"
#include "CommandSystem/CommandAllocator.h"
#include "AssetState.h"

#include <mutex>
#include <string>
#include <unordered_map>
#include <optional>

namespace plagc
{
	class ResourceFactory
	{
	public:
		
		~ResourceFactory() = default;

		ResourceFactory(const ResourceFactory&) = delete;
		ResourceFactory& operator=(const ResourceFactory&) = delete;

		void Initialize(RenderFrame& writeFrame);
		void Shutdown() noexcept;
		static ResourceFactory& Get();

		// Rebind only at the synchronized frame boundary, with no active producers.
		void SetWriteFrame(RenderFrame& writeFrame) { m_WriteFrame = &writeFrame; }

		void InitializeMaterialSystem(const std::string& hlmsPath);

		// --- 1. Low-Level Asset Creation ---
		void AddResourceLocation(const std::string& path, const std::string& group = "General", bool recursive = false);

		ResourceHandle CreateMesh(const std::string& name, const std::string& group = "General");
		ResourceHandle CreateTexture(const std::string& name, const std::string& group = "General", TextureUsage usage = TextureUsage::ColorSRGB, TextureKind kind = TextureKind::Texture2D);
		MaterialHandle CreateMaterial(MaterialType type, const std::string& name);

		void ReleaseResource(ResourceHandle resource);
		void DestroyMaterial(MaterialHandle material);
		AssetState GetResourceState(ResourceHandle resource) const;
		AssetState GetMaterialState(MaterialHandle material) const;

		void SetMaterialColor(MaterialHandle material, const MaterialColor& color);
		void SetMaterialTexture(MaterialHandle material, MaterialTexture slot, const std::string& filename);
        void SetMaterialTexture(MaterialHandle material, MaterialTexture slot, ResourceHandle texture);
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

	private:
        friend class MeshFactory;
        friend class TextureFactory;
        friend class CompositorFactory;
        ResourceHandle CreateRenderTexture(const std::string&, const RenderTextureSettings&);
        void RequireRenderTargetRequest(ResourceHandle) const;
        friend class PBSMaterialFactory;
        friend class UnlitMaterialFactory;
        AssetState GetTypedResourceState(ResourceHandle handle, bool texture) const;
        void ReleaseTypedResource(ResourceHandle handle, bool texture);
        void RequireTextureRequest(ResourceHandle handle) const;
        TextureKind RequireTextureKind(ResourceHandle handle) const;
        std::unordered_map<std::string,ResourceHandle> m_ResourcesByKey;

		explicit ResourceFactory() = default;

		template<typename T, typename... Args>
		void SubmitCommand(Args&&... args);

		RenderFrame* m_WriteFrame = nullptr;
		mutable std::mutex m_ResourceMutex;
		mutable std::mutex m_MaterialMutex;
		struct ResourceRequest
		{
			std::string Key;
			std::optional<TextureUsage> Usage;
			AssetStateRef State;
            TextureKind Kind = TextureKind::Texture2D;
            std::optional<RenderTextureSettings> RenderTarget;
		};
		struct MaterialRequest
		{
			std::string Name;
			MaterialType Type;
			AssetStateRef State;
		};
		std::unordered_map<ResourceHandle, ResourceRequest> m_RequestedResources;
		std::unordered_map<MaterialHandle, MaterialRequest> m_CreatedMaterials;
	};
}
