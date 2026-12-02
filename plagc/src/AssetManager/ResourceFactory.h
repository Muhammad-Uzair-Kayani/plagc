#pragma once

#include "Contracts/RenderSystem/ResourceManager.h"
#include "ResourceHandle.h"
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

		MeshHandle CreateMesh(const std::string& name, const std::string& group = "General");
		TextureHandle CreateTexture(const std::string& name, const std::string& group = "General", TextureUsage usage = TextureUsage::ColorSRGB, TextureKind kind = TextureKind::Texture2D);
		void ReleaseResource(ResourceHandle resource);
		AssetState GetResourceState(ResourceHandle resource) const;
        TextureHandle CreateRenderTexture(const std::string& name, const RenderTextureSettings& settings = {});
        void ReleaseMesh(MeshHandle h) { ReleaseTypedResource(h.AsResource(), false); }
        AssetState GetResourceState(MeshHandle h) const { return GetTypedResourceState(h.AsResource(), false); }
        void ReleaseTexture(TextureHandle h) { ReleaseTypedResource(h.AsResource(), true); }
        AssetState GetResourceState(TextureHandle h) const { return GetTypedResourceState(h.AsResource(), true); }

    private:
        friend class CompositorFactory;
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
		struct ResourceRequest
		{
			std::string Key;
			std::optional<TextureUsage> Usage;
			AssetStateRef State;
            TextureKind Kind = TextureKind::Texture2D;
            std::optional<RenderTextureSettings> RenderTarget;
		};
		std::unordered_map<ResourceHandle, ResourceRequest> m_RequestedResources;
	};
}
