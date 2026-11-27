#pragma once
#include "Command.h"
#include "Contracts/RenderSystem/MaterialSystem.h"

#include <string>
#include <utility>

namespace plagc
{
	class CreateMaterialCommand final : public Command
	{
	public:
		CreateMaterialCommand(MaterialSystem& system, MaterialType type, std::string name)
			: m_System(system), m_Type(type), m_Name(std::move(name)) {
		}

		void Execute() override
		{
			m_System.RegisterMaterial(m_Type, m_Name);
		}

	private:
		MaterialSystem& m_System;
		MaterialType m_Type;
		std::string m_Name;
	};

	class DestroyMaterialCommand final : public Command
	{
	public:
		DestroyMaterialCommand(MaterialSystem& system, MaterialHandle handle)
			: m_System(system), m_Handle(handle) {
		}

		void Execute() override
		{
			m_System.DestroyMaterial(m_Handle);
		}

	private:
		MaterialSystem& m_System;
		MaterialHandle m_Handle;
	};

	class SetMaterialColorCommand final : public Command
	{
	public:
		SetMaterialColorCommand(MaterialSystem& system, MaterialHandle handle, const MaterialColor& color)
			: m_System(system), m_Handle(handle), m_Color(color) {
		}

		void Execute() override
		{
			m_System.SetColor(m_Handle, m_Color);
		}

	private:
		MaterialSystem& m_System;
		MaterialHandle m_Handle;
		MaterialColor m_Color;
	};

	class SetMaterialTextureCommand final : public Command
	{
	public:
		SetMaterialTextureCommand(MaterialSystem& system, MaterialHandle handle, MaterialTexture slot, std::string filename)
			: m_System(system), m_Handle(handle), m_Slot(slot), m_Filename(std::move(filename)) {
		}

		void Execute() override
		{
			m_System.SetTexture(m_Handle, m_Slot, m_Filename);
		}

	private:
		MaterialSystem& m_System;
		MaterialHandle m_Handle;
		MaterialTexture m_Slot;
		std::string m_Filename;
	};

	class SetMaterialRoughnessCommand final : public Command
	{
	public:
		SetMaterialRoughnessCommand(MaterialSystem& system, MaterialHandle handle, float roughness)
			: m_System(system), m_Handle(handle), m_Roughness(roughness) {
		}

		void Execute() override
		{
			m_System.SetRoughness(m_Handle, m_Roughness);
		}

	private:
		MaterialSystem& m_System;
		MaterialHandle m_Handle;
		float m_Roughness;
	};

	class SetMaterialMetalnessCommand final : public Command
	{
	public:
		SetMaterialMetalnessCommand(MaterialSystem& system, MaterialHandle handle, float metalness)
			: m_System(system), m_Handle(handle), m_Metalness(metalness) {
		}

		void Execute() override
		{
			m_System.SetMetalness(m_Handle, m_Metalness);
		}

	private:
		MaterialSystem& m_System;
		MaterialHandle m_Handle;
		float m_Metalness;
	};

	class SetMaterialReceiveShadowsCommand final : public Command
	{
	public:
		SetMaterialReceiveShadowsCommand(MaterialSystem& system, MaterialHandle handle, bool enabled)
			: m_System(system), m_Handle(handle), m_Enabled(enabled) {
		}

		void Execute() override
		{
			m_System.SetReceiveShadows(m_Handle, m_Enabled);
		}

	private:
		MaterialSystem& m_System;
		MaterialHandle m_Handle;
		bool m_Enabled;
	};
}
