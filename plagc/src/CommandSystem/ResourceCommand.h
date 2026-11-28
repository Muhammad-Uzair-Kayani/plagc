#pragma once
#include "Command.h"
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
			m_Operation.Execute([this] { ResourceManager::Get().LoadMesh(m_Handle, m_Name, m_Group); });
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
		LoadTextureCommand(ResourceHandle handle, std::string name, std::string group = "General", TextureUsage usage = TextureUsage::ColorSRGB, AssetStateRef state = {})
			: m_Handle(handle), m_Name(std::move(name)), m_Group(std::move(group)), m_Usage(usage), m_Operation(std::move(state)) {
		}

		void Execute(RenderContext&) override
		{
			m_Operation.Execute([this] { ResourceManager::Get().LoadTexture(m_Handle, m_Name, m_Group, m_Usage); });
		}

	private:
		ResourceHandle m_Handle;
		std::string m_Name;
		std::string m_Group;
		TextureUsage m_Usage;
		AssetOperation m_Operation;
	};

	class ReleaseResourceCommand final : public Command
	{
	public:
		ReleaseResourceCommand(ResourceHandle handle, AssetStateRef state = {})
			: m_Handle(handle), m_Operation(std::move(state), true) {
		}

		void Execute(RenderContext&) override
		{
			m_Operation.Execute([this] { ResourceManager::Get().ReleaseResource(m_Handle); });
		}

	private:
		ResourceHandle m_Handle;
		AssetOperation m_Operation;
	};
}
