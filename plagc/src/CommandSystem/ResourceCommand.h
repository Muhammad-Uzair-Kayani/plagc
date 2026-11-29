#pragma once
#include "Command.h"
#include <optional>
#include "AssetManager/AssetState.h"
#include "Contracts/RenderSystem/ResourceManager.h"

#include <string>
#include <utility>

namespace plagc
{
	class AddResourceLocationCommand final : public Command
	{
	public:
		AddResourceLocationCommand(std::string path, std::string group = "General", bool recursive = false)
			: m_Path(std::move(path)), m_Group(std::move(group)), m_Recursive(recursive) {
		}

		void Execute(RenderContext&) override
		{
			ResourceManager::Get().AddResourceLocation(m_Path, m_Group, m_Recursive);
		}

	private:
		std::string m_Path;
		std::string m_Group;
		bool m_Recursive;
	};

	class LoadMeshCommand final : public Command
	{
	public:
		LoadMeshCommand(ResourceHandle handle, std::string name, std::string group = "General", AssetStateRef state = {})
			: m_Handle(handle), m_Name(std::move(name)), m_Group(std::move(group)), m_Operation(std::move(state)) {
		}

		void Execute(RenderContext&) override
		{
			m_Operation.Execute([this] { if (ResourceManager::Get().LoadMesh(m_Handle, m_Name, m_Group) != m_Handle) throw std::runtime_error("Mesh identity mismatch"); });
		}

	private:
		ResourceHandle m_Handle;
		std::string m_Name;
		std::string m_Group;
		AssetOperation m_Operation;
	};

	class LoadTextureCommand final : public Command
	{
	public:
		LoadTextureCommand(ResourceHandle handle, std::string name, std::string group = "General", TextureUsage usage = TextureUsage::ColorSRGB, AssetStateRef state = {}, TextureKind kind = TextureKind::Texture2D)
			: m_Handle(handle), m_Name(std::move(name)), m_Group(std::move(group)), m_Usage(usage), m_Kind(kind), m_Operation(std::move(state)) {
		}

		void Execute(RenderContext&) override
		{
			m_Operation.Execute([this] { if (ResourceManager::Get().LoadTexture(m_Handle, m_Name, m_Group, m_Usage, m_Kind) != m_Handle) throw std::runtime_error("Texture identity mismatch"); });
		}

	private:
		ResourceHandle m_Handle;
		std::string m_Name;
		std::string m_Group;
		TextureUsage m_Usage;
        TextureKind m_Kind;
		AssetOperation m_Operation;
	};

    class CreateRenderTextureCommand final : public Command
    {
    public:
        CreateRenderTextureCommand(ResourceHandle h, std::string name, RenderTextureSettings settings, AssetStateRef state)
            : m_Handle(h), m_Name(std::move(name)), m_Settings(settings), m_Operation(std::move(state)) {}
        void Execute(RenderContext&) override { m_Operation.Execute([&] {
            if (ResourceManager::Get().CreateRenderTexture(m_Handle,m_Name,m_Settings)!=m_Handle) throw std::logic_error("Render texture identity mismatch");
        }); }
    private:
        ResourceHandle m_Handle; std::string m_Name; RenderTextureSettings m_Settings; AssetOperation m_Operation;
    };
	class ReleaseResourceCommand final : public Command
	{
	public:
		ReleaseResourceCommand(ResourceHandle handle, AssetStateRef state = {}, std::optional<bool> texture = {})
			: m_Handle(handle), m_Texture(texture), m_Operation(std::move(state), true) {
		}

		void Execute(RenderContext&) override
		{
			m_Operation.Execute([this] {
                auto& manager = ResourceManager::Get();
                if (m_Texture && (*m_Texture ? manager.GetTexture(m_Handle)==nullptr : manager.GetMesh(m_Handle)==nullptr)) throw std::invalid_argument("Incorrect or stale resource handle");
                manager.ReleaseResource(m_Handle);
            });
		}

	private:
		ResourceHandle m_Handle;
        std::optional<bool> m_Texture;
		AssetOperation m_Operation;
	};
}
