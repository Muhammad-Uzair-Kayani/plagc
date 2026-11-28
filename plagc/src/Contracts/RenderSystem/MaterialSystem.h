#pragma once
#include "Core/Core.h"
#include "Contracts/RenderSystem/Material.h"

#include <cstdint>
#include <string>

namespace plagc
{
	class MaterialSystem
	{
	public:
		virtual ~MaterialSystem() = default;

		virtual MaterialHandle RegisterMaterial( MaterialHandle handle, MaterialType type, const std::string& name) = 0;

		virtual MaterialHandle GetMaterial( const std::string& name ) const = 0;

		virtual void DestroyMaterial( MaterialHandle material) = 0;

        virtual Material* GetMaterial(MaterialHandle handle) const = 0;

	};

    Owner<MaterialSystem> CreateMaterialSystem(const std::string& hlmsPath);
}