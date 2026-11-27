#pragma once
#include "Command.h"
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

		void Execute() override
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
		LoadMeshCommand(std::string name, std::string group = "General")
			: m_Name(std::move(name)), m_Group(std::move(group)) {
		}

		void Execute() override
		{
			ResourceManager::Get().LoadMesh(m_Name, m_Group);
		}

	private:
		std::string m_Name;
		std::string m_Group;
	};

	class LoadTextureCommand final : public Command
	{
	public:
		LoadTextureCommand(std::string name, std::string group = "General", TextureUsage usage = TextureUsage::ColorSRGB)
			: m_Name(std::move(name)), m_Group(std::move(group)), m_Usage(usage) {
		}

		void Execute() override
		{
			ResourceManager::Get().LoadTexture(m_Name, m_Group, m_Usage);
		}

	private:
		std::string m_Name;
		std::string m_Group;
		TextureUsage m_Usage;
	};

	class ReleaseResourceCommand final : public Command
	{
	public:
		explicit ReleaseResourceCommand(ResourceHandle handle)
			: m_Handle(handle) {
		}

		void Execute() override
		{
			ResourceManager::Get().ReleaseResource(m_Handle);
		}

	private:
		ResourceHandle m_Handle;
	};
}
