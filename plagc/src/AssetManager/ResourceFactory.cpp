#include "pch.h"
#include "ResourceFactory.h"
#include "AssetHandle.h"
#include "CommandSystem/MaterialCommands.h"
#include "CommandSystem/ResourceCommand.h"

#include <utility>
#include <stdexcept>
#include <atomic>
#include <limits>

namespace plagc
{

	void ResourceFactory::Initialize(RenderFrame& writeFrame)
	{
		if (m_WriteFrame) throw std::logic_error("ResourceFactory already initialized");
		m_WriteFrame = &writeFrame;
	}

	void ResourceFactory::Shutdown() noexcept
	{
		// Application stops producers and drains commands before resetting the factory.
		m_RequestedResources.clear();
        m_ResourcesByKey.clear();
		m_CreatedMaterials.clear();
		m_WriteFrame = nullptr;
	}

	ResourceFactory& ResourceFactory::Get()
	{
		static ResourceFactory resourceFactory;
		return resourceFactory;
	}

	template<typename T, typename... Args>
	void ResourceFactory::SubmitCommand(Args&&... args)
	{
		if (!m_WriteFrame) throw std::logic_error("ResourceFactory is not initialized");
		auto& allocator = CommandAllocator::Get();
		auto* command = allocator.Allocate<T>(std::forward<Args>(args)...);
		// PushCommand must succeed or throw before publishing the pointer.
		try
		{
			if (!m_WriteFrame->PushCommand(command))
				throw std::runtime_error("Render command queue is full");
		}
		catch (...)
		{
			allocator.DeAllocate(command);
			throw;
		}
		// The renderer owns the command after successful publication.
	}

	void ResourceFactory::AddResourceLocation(const std::string& path, const std::string& group, bool recursive)
	{
		SubmitCommand<AddResourceLocationCommand>(path, group, recursive);
	}

	namespace
	{
        ResourceHandle NextResourceIdentity()
        {
            static std::atomic<ResourceHandle> next{1};
            auto id = next.load();
            do { if (id == (std::numeric_limits<ResourceHandle>::max)()) throw std::overflow_error("Resource identities exhausted"); }
            while (!next.compare_exchange_weak(id,id+1));
            return id;
        }
		bool BeginRequest(const AssetStateRef& state, AssetState& previous)
		{
			previous = state->load(std::memory_order_acquire);
			if (previous == AssetState::ReleaseRequested)
				throw std::runtime_error("Asset release is still pending");
			if (previous != AssetState::Unloaded && previous != AssetState::Failed)
				return false;
			state->store(AssetState::Requested, std::memory_order_release);
			return true;
		}

		bool BeginRelease(const AssetStateRef& state)
		{
			const auto previous = state->load(std::memory_order_acquire);
			if (previous == AssetState::Unloaded || previous == AssetState::ReleaseRequested)
				return false;
			if (previous == AssetState::Failed)
			{
				state->store(AssetState::Unloaded, std::memory_order_release);
				return false;
			}
			if (previous != AssetState::Ready)
				throw std::runtime_error("Wait until the asset request completes before releasing it");
			state->store(AssetState::ReleaseRequested, std::memory_order_release);
			return true;
		}
	}

	void ResourceFactory::InitializeMaterialSystem(const std::string& hlmsPath)
	{
		SubmitCommand<InitializeMaterialSystemCommand>(hlmsPath);
	}

    ResourceHandle ResourceFactory::CreateMesh(const std::string& name, const std::string& group)
    {
        if (name.empty() || group.empty()) throw std::invalid_argument("Resource name/group cannot be empty");
        
        const auto key = MakeResourceKey("Mesh",name,group);
        std::lock_guard lock(m_ResourceMutex);
        auto byKey = m_ResourcesByKey.find(key);
        if (byKey != m_ResourcesByKey.end())
        {
            auto& old = m_RequestedResources.at(byKey->second);
            const auto state = old.State->load();
            
            if (state == AssetState::ReleaseRequested) throw std::runtime_error("Resource release pending");
            if (state != AssetState::Unloaded && state != AssetState::Failed) return byKey->second;
        }
        const auto handle = NextResourceIdentity();
        auto state = std::make_shared<std::atomic<AssetState>>(AssetState::Requested);
        m_RequestedResources.emplace(handle,ResourceRequest{key,{},state});
        try { m_ResourcesByKey.insert_or_assign(key,handle); SubmitCommand<LoadMeshCommand>(handle,name,group,state); }
        catch (...) { m_RequestedResources.erase(handle); auto i=m_ResourcesByKey.find(key); if(i!=m_ResourcesByKey.end() && i->second==handle) m_ResourcesByKey.erase(i); throw; }
        return handle;
    }

    ResourceHandle ResourceFactory::CreateTexture(const std::string& name, const std::string& group, TextureUsage usage, TextureKind kind)
    {
        if (name.empty() || group.empty()) throw std::invalid_argument("Resource name/group cannot be empty");
        if (name.starts_with("plagc.")) throw std::invalid_argument("Reserved native texture prefix");
        if (group=="plagc.RenderTargets") throw std::invalid_argument("Reserved render texture group");
        ValidateTextureKind(kind);
        if (usage < TextureUsage::ColorSRGB || usage > TextureUsage::Normal || (kind==TextureKind::Cubemap && usage==TextureUsage::Normal) || (kind==TextureKind::Lookup2D && usage!=TextureUsage::Linear)) throw std::invalid_argument("Invalid texture usage");
        const auto key = MakeResourceKey("Tex",name,group);
        std::lock_guard lock(m_ResourceMutex);
        auto byKey = m_ResourcesByKey.find(key);
        if (byKey != m_ResourcesByKey.end())
        {
            auto& old = m_RequestedResources.at(byKey->second);
            const auto state = old.State->load();
            if (old.RenderTarget || old.Usage != usage || old.Kind != kind) throw std::runtime_error("Texture requested with a different usage: " + name);
            if (state == AssetState::ReleaseRequested) throw std::runtime_error("Resource release pending");
            if (state != AssetState::Unloaded && state != AssetState::Failed) return byKey->second;
        }
        const auto handle = NextResourceIdentity();
        auto state = std::make_shared<std::atomic<AssetState>>(AssetState::Requested);
        m_RequestedResources.emplace(handle,ResourceRequest{key,usage,state,kind});
        try { m_ResourcesByKey.insert_or_assign(key,handle); SubmitCommand<LoadTextureCommand>(handle,name,group,usage,state,kind); }
        catch (...) { m_RequestedResources.erase(handle); auto i=m_ResourcesByKey.find(key); if(i!=m_ResourcesByKey.end() && i->second==handle) m_ResourcesByKey.erase(i); throw; }
        return handle;
    }

    ResourceHandle ResourceFactory::CreateRenderTexture(const std::string& name, const RenderTextureSettings& settings)
    {
        ValidateRenderTextureSettings(settings);
        if (name.empty()) throw std::invalid_argument("Render texture name cannot be empty");
        const auto key = MakeResourceKey("Tex",name,"plagc.RenderTargets");
        std::lock_guard lock(m_ResourceMutex);
        if (auto it=m_ResourcesByKey.find(key); it!=m_ResourcesByKey.end()) {
            const auto& old=m_RequestedResources.at(it->second); auto state=old.State->load();
            if (old.RenderTarget!=settings) throw std::invalid_argument("Render texture settings conflict");
            if (state==AssetState::ReleaseRequested) throw std::logic_error("Resource release pending");
            if (state!=AssetState::Unloaded && state!=AssetState::Failed) return it->second;
        }
        auto h=NextResourceIdentity(); auto state=std::make_shared<std::atomic<AssetState>>(AssetState::Requested);
        auto usage=settings.Format==RenderTextureFormat::RGBA8SRGB?TextureUsage::ColorSRGB:TextureUsage::Linear;
        m_RequestedResources.emplace(h,ResourceRequest{key,usage,state,TextureKind::Texture2D,settings});
        try { m_ResourcesByKey.insert_or_assign(key,h); SubmitCommand<CreateRenderTextureCommand>(h,name,settings,state); }
        catch (...) { m_RequestedResources.erase(h); m_ResourcesByKey.erase(key); throw; }
        return h;
    }
    void ResourceFactory::RequireRenderTargetRequest(ResourceHandle h) const
    {
        std::lock_guard lock(m_ResourceMutex); auto it=m_RequestedResources.find(h);
        if (it==m_RequestedResources.end() || !it->second.RenderTarget) throw std::invalid_argument("Expected render texture");
        auto s=it->second.State->load();
        if (s!=AssetState::Requested && s!=AssetState::Loading && s!=AssetState::Ready) throw std::invalid_argument("Render texture unavailable");
    }

	MaterialHandle ResourceFactory::CreateMaterial(MaterialType type, const std::string& name)
	{
		const MaterialHandle handle = MakeAssetHandle(name);
		std::lock_guard lock(m_MaterialMutex);
		auto it = m_CreatedMaterials.find(handle);
		if (it == m_CreatedMaterials.end())
			it = m_CreatedMaterials.emplace(handle, MaterialRequest{name, type, std::make_shared<std::atomic<AssetState>>(AssetState::Unloaded)}).first;
		auto& record = it->second;
		if (record.Name != name) throw std::runtime_error("Material handle collision");
		if (record.Type != type) throw std::runtime_error("Material requested with a different type: " + name);
		AssetState previous;
		if (BeginRequest(record.State, previous))
		{
			try { SubmitCommand<CreateMaterialCommand>(handle, type, name, record.State); }
			catch (...) { record.State->store(previous, std::memory_order_release); throw; }
		}
		return handle;
	}

	void ResourceFactory::ReleaseResource(ResourceHandle resource)
	{
		std::lock_guard lock(m_ResourceMutex);
		auto it = m_RequestedResources.find(resource);
		if (it == m_RequestedResources.end()) throw std::invalid_argument("Unknown resource handle");
		const auto& state = it->second.State;
		if (BeginRelease(state))
		{
			try { SubmitCommand<ReleaseResourceCommand>(resource, state); }
			catch (...) { state->store(AssetState::Ready, std::memory_order_release); throw; }
		}
	}

	void ResourceFactory::DestroyMaterial(MaterialHandle material)
	{
		std::lock_guard lock(m_MaterialMutex);
		auto it = m_CreatedMaterials.find(material);
		if (it == m_CreatedMaterials.end()) throw std::invalid_argument("Unknown material handle");
		const auto& state = it->second.State;
		if (BeginRelease(state))
		{
			try { SubmitCommand<DestroyMaterialCommand>(material, state); }
			catch (...) { state->store(AssetState::Ready, std::memory_order_release); throw; }
		}
	}

	AssetState ResourceFactory::GetResourceState(ResourceHandle resource) const
	{
		std::lock_guard lock(m_ResourceMutex);
		const auto it = m_RequestedResources.find(resource);
		return it == m_RequestedResources.end() ? AssetState::Unloaded : it->second.State->load(std::memory_order_acquire);
	}

	AssetState ResourceFactory::GetMaterialState(MaterialHandle material) const
	{
		std::lock_guard lock(m_MaterialMutex);
		const auto it = m_CreatedMaterials.find(material);
		return it == m_CreatedMaterials.end() ? AssetState::Unloaded : it->second.State->load(std::memory_order_acquire);
	}

	void ResourceFactory::SetMaterialColor(MaterialHandle material, const MaterialColor& color)
	{
		std::lock_guard lock(m_MaterialMutex);
		if (auto it = m_CreatedMaterials.find(material); it != m_CreatedMaterials.end())
		{
			const auto state = it->second.State->load(std::memory_order_acquire);
			if (state == AssetState::Unloaded || state == AssetState::Failed || state == AssetState::ReleaseRequested)
				throw std::runtime_error("Material is not available for updates");
		}
		SubmitCommand<SetMaterialColorCommand>(material, color);
	}

	void ResourceFactory::SetMaterialTexture(MaterialHandle material, MaterialTexture slot, const std::string& filename)
	{
		std::lock_guard lock(m_MaterialMutex);
		if (auto it = m_CreatedMaterials.find(material); it != m_CreatedMaterials.end())
		{
			const auto state = it->second.State->load(std::memory_order_acquire);
			if (state == AssetState::Unloaded || state == AssetState::Failed || state == AssetState::ReleaseRequested)
				throw std::runtime_error("Material is not available for updates");
		}
		SubmitCommand<SetMaterialTextureCommand>(material, slot, filename);
	}

    void ResourceFactory::SetMaterialTexture(MaterialHandle material, MaterialTexture slot, ResourceHandle texture)
    {
        std::scoped_lock lock(m_ResourceMutex, m_MaterialMutex);
        const auto resource = m_RequestedResources.find(texture);
        const auto mat = m_CreatedMaterials.find(material);
        if (resource == m_RequestedResources.end() || !resource->second.Usage || mat == m_CreatedMaterials.end())
            throw std::invalid_argument("Unknown material or texture handle");
        const auto available = [](const AssetStateRef& ref)
        {
            const auto state = ref->load(std::memory_order_acquire);
            return state == AssetState::Requested || state == AssetState::Loading || state == AssetState::Ready;
        };
        if (!available(resource->second.State) || !available(mat->second.State))
            throw std::runtime_error("Material or texture is not available");
        SubmitCommand<SetMaterialTextureCommand>(material, slot, texture);
    }

	void ResourceFactory::SetMaterialRoughness(MaterialHandle material, float roughness)
	{
		std::lock_guard lock(m_MaterialMutex);
		if (auto it = m_CreatedMaterials.find(material); it != m_CreatedMaterials.end())
		{
			const auto state = it->second.State->load(std::memory_order_acquire);
			if (state == AssetState::Unloaded || state == AssetState::Failed || state == AssetState::ReleaseRequested)
				throw std::runtime_error("Material is not available for updates");
		}
		SubmitCommand<SetMaterialRoughnessCommand>(material, roughness);
	}

	void ResourceFactory::SetMaterialMetalness(MaterialHandle material, float metalness)
	{
		std::lock_guard lock(m_MaterialMutex);
		if (auto it = m_CreatedMaterials.find(material); it != m_CreatedMaterials.end())
		{
			const auto state = it->second.State->load(std::memory_order_acquire);
			if (state == AssetState::Unloaded || state == AssetState::Failed || state == AssetState::ReleaseRequested)
				throw std::runtime_error("Material is not available for updates");
		}
		SubmitCommand<SetMaterialMetalnessCommand>(material, metalness);
	}

	void ResourceFactory::SetMaterialReceiveShadows(MaterialHandle material, bool enabled)
	{
		std::lock_guard lock(m_MaterialMutex);
		if (auto it = m_CreatedMaterials.find(material); it != m_CreatedMaterials.end())
		{
			const auto state = it->second.State->load(std::memory_order_acquire);
			if (state == AssetState::Unloaded || state == AssetState::Failed || state == AssetState::ReleaseRequested)
				throw std::runtime_error("Material is not available for updates");
		}
		SubmitCommand<SetMaterialReceiveShadowsCommand>(material, enabled);
	}

	MaterialHandle ResourceFactory::CreatePBRMaterial(
		const std::string& name,
		const std::string& albedoTex,
		const std::string& normalTex,
		const std::string& roughnessTex,
		float roughness,
		float metalness)
	{
		MaterialHandle handle = CreateMaterial(MaterialType::PBS, name);

		if (!albedoTex.empty())
			SetMaterialTexture(handle, MaterialTexture::BaseColor, albedoTex);

		if (!normalTex.empty())
			SetMaterialTexture(handle, MaterialTexture::Normal, normalTex);

		if (!roughnessTex.empty())
			SetMaterialTexture(handle, MaterialTexture::Roughness, roughnessTex);

		SetMaterialRoughness(handle, roughness);
		SetMaterialMetalness(handle, metalness);

		return handle;
	}

	MaterialHandle ResourceFactory::CreateUnlitMaterial(const std::string& name, const MaterialColor& color)
	{
		MaterialHandle handle = CreateMaterial(MaterialType::Unlit, name);
		SetMaterialColor(handle, color);
		return handle;
	}
    AssetState ResourceFactory::GetTypedResourceState(ResourceHandle h, bool texture) const
    {
        std::lock_guard lock(m_ResourceMutex);
        auto i=m_RequestedResources.find(h);
        return i==m_RequestedResources.end() || i->second.Usage.has_value()!=texture ? AssetState::Unloaded : i->second.State->load();
    }
    void ResourceFactory::RequireTextureRequest(ResourceHandle h) const
    {
        auto s=GetTypedResourceState(h,true);
        if (s!=AssetState::Requested && s!=AssetState::Loading && s!=AssetState::Ready) throw std::invalid_argument("Texture unavailable");
    }
    TextureKind ResourceFactory::RequireTextureKind(ResourceHandle h) const
    {
        std::lock_guard lock(m_ResourceMutex);
        auto i=m_RequestedResources.find(h);
        if (i==m_RequestedResources.end() || !i->second.Usage) throw std::invalid_argument("Invalid texture handle");
        auto state=i->second.State->load();
        if (state!=AssetState::Requested && state!=AssetState::Loading && state!=AssetState::Ready) throw std::invalid_argument("Texture unavailable");
        return i->second.Kind;
    }
    void ResourceFactory::ReleaseTypedResource(ResourceHandle h, bool texture)
    {
        std::lock_guard lock(m_ResourceMutex);
        auto i=m_RequestedResources.find(h);
        if (i==m_RequestedResources.end() || i->second.Usage.has_value()!=texture) throw std::invalid_argument("Incorrect resource handle");
        auto state=i->second.State;
        if (state->load()!=AssetState::Ready) throw std::invalid_argument("Resource is not ready");
        state->store(AssetState::ReleaseRequested);
        try { SubmitCommand<ReleaseResourceCommand>(h,state,texture); }
        catch (...) { state->store(AssetState::Ready); throw; }
    }

}
