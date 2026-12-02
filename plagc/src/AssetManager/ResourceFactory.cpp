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

    MeshHandle ResourceFactory::CreateMesh(const std::string& name, const std::string& group)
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
            if (state != AssetState::Unloaded && state != AssetState::Failed) return MeshHandle(byKey->second);
        }
        const auto handle = NextResourceIdentity();
        auto state = std::make_shared<std::atomic<AssetState>>(AssetState::Requested);
        m_RequestedResources.emplace(handle,ResourceRequest{key,{},state});
        try { m_ResourcesByKey.insert_or_assign(key,handle); SubmitCommand<LoadMeshCommand>(handle,name,group,state); }
        catch (...) { m_RequestedResources.erase(handle); auto i=m_ResourcesByKey.find(key); if(i!=m_ResourcesByKey.end() && i->second==handle) m_ResourcesByKey.erase(i); throw; }
        return MeshHandle(handle);
    }

    TextureHandle ResourceFactory::CreateTexture(const std::string& name, const std::string& group, TextureUsage usage, TextureKind kind)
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
            if (state != AssetState::Unloaded && state != AssetState::Failed) return TextureHandle(byKey->second);
        }
        const auto handle = NextResourceIdentity();
        auto state = std::make_shared<std::atomic<AssetState>>(AssetState::Requested);
        m_RequestedResources.emplace(handle,ResourceRequest{key,usage,state,kind});
        try { m_ResourcesByKey.insert_or_assign(key,handle); SubmitCommand<LoadTextureCommand>(handle,name,group,usage,state,kind); }
        catch (...) { m_RequestedResources.erase(handle); auto i=m_ResourcesByKey.find(key); if(i!=m_ResourcesByKey.end() && i->second==handle) m_ResourcesByKey.erase(i); throw; }
        return TextureHandle(handle);
    }

    TextureHandle ResourceFactory::CreateRenderTexture(const std::string& name, const RenderTextureSettings& settings)
    {
        ValidateRenderTextureSettings(settings);
        if (name.empty()) throw std::invalid_argument("Render texture name cannot be empty");
        const auto key = MakeResourceKey("Tex",name,"plagc.RenderTargets");
        std::lock_guard lock(m_ResourceMutex);
        if (auto it=m_ResourcesByKey.find(key); it!=m_ResourcesByKey.end()) {
            const auto& old=m_RequestedResources.at(it->second); auto state=old.State->load();
            if (old.RenderTarget!=settings) throw std::invalid_argument("Render texture settings conflict");
            if (state==AssetState::ReleaseRequested) throw std::logic_error("Resource release pending");
            if (state!=AssetState::Unloaded && state!=AssetState::Failed) return TextureHandle(it->second);
        }
        auto h=NextResourceIdentity(); auto state=std::make_shared<std::atomic<AssetState>>(AssetState::Requested);
        auto usage=settings.Format==RenderTextureFormat::RGBA8SRGB?TextureUsage::ColorSRGB:TextureUsage::Linear;
        m_RequestedResources.emplace(h,ResourceRequest{key,usage,state,TextureKind::Texture2D,settings});
        try { m_ResourcesByKey.insert_or_assign(key,h); SubmitCommand<CreateRenderTextureCommand>(h,name,settings,state); }
        catch (...) { m_RequestedResources.erase(h); m_ResourcesByKey.erase(key); throw; }
        return TextureHandle(h);
    }
    void ResourceFactory::RequireRenderTargetRequest(ResourceHandle h) const
    {
        std::lock_guard lock(m_ResourceMutex); auto it=m_RequestedResources.find(h);
        if (it==m_RequestedResources.end() || !it->second.RenderTarget) throw std::invalid_argument("Expected render texture");
        auto s=it->second.State->load();
        if (s!=AssetState::Requested && s!=AssetState::Loading && s!=AssetState::Ready) throw std::invalid_argument("Render texture unavailable");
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

	AssetState ResourceFactory::GetResourceState(ResourceHandle resource) const
	{
		std::lock_guard lock(m_ResourceMutex);
		const auto it = m_RequestedResources.find(resource);
		return it == m_RequestedResources.end() ? AssetState::Unloaded : it->second.State->load(std::memory_order_acquire);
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
