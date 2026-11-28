#pragma once
#include "Command.h"
#include "AssetManager/AssetState.h"
#include "Contracts/RenderSystem/MaterialSystem.h"

#include <string>
#include <optional>
#include <stdexcept>
#include "Contracts/RenderSystem/ResourceManager.h"
#include <utility>

namespace plagc
{
	class InitializeMaterialSystemCommand final : public Command
	{
	public:
		explicit InitializeMaterialSystemCommand(std::string hlmsPath) : m_HlmsPath(std::move(hlmsPath)) {}

		void Execute(RenderContext& context) override
		{
			context.InitializeMaterialSystem(m_HlmsPath);
		}

	private:
		std::string m_HlmsPath;
	};

	class CreateMaterialCommand final : public Command
	{
	public:
		CreateMaterialCommand(MaterialHandle handle, MaterialType type, std::string name, AssetStateRef state = {})
			: m_Handle(handle), m_Type(type), m_Name(std::move(name)), m_Operation(std::move(state)) {
		}

		void Execute(RenderContext& context) override
		{
			m_Operation.Execute([this, &context] { context.GetMaterialSystem().RegisterMaterial(m_Handle, m_Type, m_Name); });
		}

	private:
		MaterialHandle m_Handle;
		MaterialType m_Type;
		std::string m_Name;
		AssetOperation m_Operation;
	};

	class DestroyMaterialCommand final : public Command
	{
	public:
		DestroyMaterialCommand(MaterialHandle handle, AssetStateRef state = {})
			: m_Handle(handle), m_Operation(std::move(state), true) {
		}

		void Execute(RenderContext& context) override
		{
			m_Operation.Execute([this, &context] { context.GetMaterialSystem().DestroyMaterial(m_Handle); });
		}

	private:
		MaterialHandle m_Handle;
		AssetOperation m_Operation;
	};

	class SetMaterialColorCommand final : public Command
	{
	public:
		SetMaterialColorCommand(MaterialHandle handle, const MaterialColor& color)
			: m_Handle(handle), m_Color(color) {
		}

		void Execute(RenderContext& context) override
		{
			auto* material = context.GetMaterialSystem().GetMaterial(m_Handle);
			if (!material) throw std::runtime_error("Invalid material handle");
			material->SetColor(m_Color);
		}

	private:
		MaterialHandle m_Handle;
		MaterialColor m_Color;
	};

	class SetMaterialTextureCommand final : public Command
	{
	public:
		SetMaterialTextureCommand(MaterialHandle handle, MaterialTexture slot, std::string filename)
			: m_Handle(handle), m_Slot(slot), m_Filename(std::move(filename)) {
		}

        SetMaterialTextureCommand(MaterialHandle handle, MaterialTexture slot, ResourceHandle texture)
            : m_Handle(handle), m_Slot(slot), m_Texture(texture) {}

		void Execute(RenderContext& context) override
		{
			auto* material = context.GetMaterialSystem().GetMaterial(m_Handle);
			if (!material) throw std::runtime_error("Invalid material handle");
			if (m_Texture)
            {
                auto* texture = ResourceManager::Get().GetTexture(*m_Texture);
                if (!texture) throw std::runtime_error("Invalid texture handle");
                material->SetTexture(m_Slot, *texture);
            }
            else material->SetTexture(m_Slot, m_Filename);
		}

	private:
		MaterialHandle m_Handle;
		MaterialTexture m_Slot;
		std::string m_Filename;
        std::optional<ResourceHandle> m_Texture;
	};

	class SetMaterialRoughnessCommand final : public Command
	{
	public:
		SetMaterialRoughnessCommand(MaterialHandle handle, float roughness)
			: m_Handle(handle), m_Roughness(roughness) {
		}

		void Execute(RenderContext& context) override
		{
			auto* material = context.GetMaterialSystem().GetMaterial(m_Handle);
			if (!material) throw std::runtime_error("Invalid material handle");
			material->SetRoughness(m_Roughness);
		}

	private:
		MaterialHandle m_Handle;
		float m_Roughness;
	};

	class SetMaterialMetalnessCommand final : public Command
	{
	public:
		SetMaterialMetalnessCommand(MaterialHandle handle, float metalness)
			: m_Handle(handle), m_Metalness(metalness) {
		}

		void Execute(RenderContext& context) override
		{
			auto* material = context.GetMaterialSystem().GetMaterial(m_Handle);
			if (!material) throw std::runtime_error("Invalid material handle");
			material->SetMetalness(m_Metalness);
		}

	private:
		MaterialHandle m_Handle;
		float m_Metalness;
	};

	class SetMaterialReceiveShadowsCommand final : public Command
	{
	public:
		SetMaterialReceiveShadowsCommand(MaterialHandle handle, bool enabled)
			: m_Handle(handle), m_Enabled(enabled) {
		}

		void Execute(RenderContext& context) override
		{
			auto* material = context.GetMaterialSystem().GetMaterial(m_Handle);
			if (!material) throw std::runtime_error("Invalid material handle");
			material->SetReceiveShadows(m_Enabled);
		}

	private:
		MaterialHandle m_Handle;
		bool m_Enabled;
	};
}
