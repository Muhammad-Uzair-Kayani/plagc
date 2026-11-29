#pragma once
#include "Core/Core.h"
#include "Contracts/RenderSystem/Material.h"
#include "Contracts/RenderSystem/Light.h"

#include <cstdint>
#include <string>
#include <stdexcept>

namespace plagc
{
	class MaterialSystem
	{
	public:
		virtual ~MaterialSystem() = default;

		virtual MaterialHandle RegisterMaterial( MaterialHandle handle, MaterialType type, const std::string& name) = 0;

        virtual MaterialHandle RegisterTypedMaterial(MaterialHandle handle, MaterialType type, const std::string& name) = 0;

        virtual MaterialHandle LoadTypedMaterialJSON(MaterialHandle,MaterialType,const std::string&,const std::string&,const std::string&)
        { throw std::logic_error("Native material JSON unavailable"); }
        virtual void SaveMaterialJSON(MaterialHandle,const std::string&)
        { throw std::logic_error("Native material JSON unavailable"); }

        virtual MaterialHandle CloneTypedMaterial(MaterialHandle source, MaterialHandle destination, MaterialType type, const std::string& name) = 0;
		virtual MaterialHandle GetMaterial( const std::string& name ) const = 0;

		virtual void DestroyMaterial( MaterialHandle material) = 0;

        virtual Material* GetMaterial(MaterialHandle handle) const = 0;
        virtual void SetAreaLightShading(const AreaLightShadingSettings&) = 0;

	};

    Owner<MaterialSystem> CreateMaterialSystem(const std::string& hlmsPath);
}