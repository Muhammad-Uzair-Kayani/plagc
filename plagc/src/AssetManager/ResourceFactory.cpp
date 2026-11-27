#include "pch.h"
#include "ResourceFactory.h"
#include "AssetHandle.h"

namespace plagc
{
	ResourceFactory::ResourceFactory(RenderFrameBuffer& writeFrame)
		: m_WriteFrame(&writeFrame)
	{
	}

	void ResourceFactory::AddResourceLocation(const std::string& path, const std::string& group, bool recursive)
	{
		m_WriteFrame->ResourceCommands.push_back(ResourceCommand{
			.Op = ResourceCommand::Type::AddLocation,
			.NameOrPath = path,
			.Group = group,
			.Recursive = recursive
			});
	}

	ResourceHandle ResourceFactory::CreateMesh(const std::string& name, const std::string& group)
	{
		const ResourceHandle handle = MakeAssetHandle(group + "::Mesh::" + name);
		if (m_RequestedResources.insert(handle).second)
		{
			m_WriteFrame->ResourceCommands.push_back(ResourceCommand{
				.Op = ResourceCommand::Type::LoadMesh,
				.Handle = handle,
				.NameOrPath = name,
				.Group = group
				});
		}
		return handle;
	}

	ResourceHandle ResourceFactory::CreateTexture(const std::string& name, const std::string& group, TextureUsage usage)
	{
		const ResourceHandle handle = MakeAssetHandle(group + "::Tex::" + name);
		if (m_RequestedResources.insert(handle).second)
		{
			m_WriteFrame->ResourceCommands.push_back(ResourceCommand{
				.Op = ResourceCommand::Type::LoadTexture,
				.Handle = handle,
				.NameOrPath = name,
				.Group = group,
				.Usage = usage
				});
		}
		return handle;
	}

	MaterialHandle ResourceFactory::CreateMaterial(MaterialType type, const std::string& name)
	{
		const MaterialHandle handle = MakeAssetHandle(name);
		if (m_CreatedMaterials.insert(handle).second)
		{
			m_WriteFrame->MaterialCommands.push_back(MaterialCommand{
				.Op = MaterialCommand::Type::Create,
				.Handle = handle,
				.MatType = type,
				.StrVal = name
				});
		}
		return handle;
	}

	void ResourceFactory::SetMaterialColor(MaterialHandle material, const MaterialColor& color)
	{
		m_WriteFrame->MaterialCommands.push_back(MaterialCommand{
			.Op = MaterialCommand::Type::SetColor,
			.Handle = material,
			.Color = color
			});
	}

	void ResourceFactory::SetMaterialTexture(MaterialHandle material, MaterialTexture slot, const std::string& filename)
	{
		m_WriteFrame->MaterialCommands.push_back(MaterialCommand{
			.Op = MaterialCommand::Type::SetTexture,
			.Handle = material,
			.TextureSlot = slot,
			.StrVal = filename
			});
	}

	void ResourceFactory::SetMaterialRoughness(MaterialHandle material, float roughness)
	{
		m_WriteFrame->MaterialCommands.push_back(MaterialCommand{
			.Op = MaterialCommand::Type::SetRoughness,
			.Handle = material,
			.FloatVal = roughness
			});
	}

	void ResourceFactory::SetMaterialMetalness(MaterialHandle material, float metalness)
	{
		m_WriteFrame->MaterialCommands.push_back(MaterialCommand{
			.Op = MaterialCommand::Type::SetMetalness,
			.Handle = material,
			.FloatVal = metalness
			});
	}

	void ResourceFactory::SetMaterialReceiveShadows(MaterialHandle material, bool enabled)
	{
		m_WriteFrame->MaterialCommands.push_back(MaterialCommand{
			.Op = MaterialCommand::Type::SetReceiveShadows,
			.Handle = material,
			.BoolVal = enabled
			});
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

	Entity ResourceFactory::CreateMeshEntity(
		World& world,
		const std::string& entityName,
		ResourceHandle mesh,
		MaterialHandle material,
		bool castShadows)
	{
		Entity entity = world.CreateEntity(entityName);
		entity.AddComponent<ItemComponent>(ItemComponent{
			.Mesh = mesh,
			.CastShadows = castShadows,
			.Visible = true
			});
		entity.AddComponent<MaterialComponent>(MaterialComponent{
			.Material = material
			});
		return entity;
	}

	Entity ResourceFactory::CreatePointLightEntity(
		World& world,
		const std::string& entityName,
		const LightColor& color,
		float power,
		float range)
	{
		Entity entity = world.CreateEntity(entityName);
		LightComponent light{};
		light.Type = LightType::Point;
		light.DiffuseColor = color;
		light.SpecularColor = color;
		light.PowerScale = power;
		light.Attenuation.Range = range;
		entity.AddComponent<LightComponent>(light);
		return entity;
	}

	Entity ResourceFactory::CreateDirectionalLightEntity(
		World& world,
		const std::string& entityName,
		const LightColor& color,
		float power)
	{
		Entity entity = world.CreateEntity(entityName);
		LightComponent light{};
		light.Type = LightType::Directional;
		light.DiffuseColor = color;
		light.SpecularColor = color;
		light.PowerScale = power;
		entity.AddComponent<LightComponent>(light);
		return entity;
	}

	Entity ResourceFactory::CreateCameraEntity(
		World& world,
		const std::string& entityName,
		float fovYDegrees,
		float nearClip,
		float farClip,
		bool isPrimary)
	{
		Entity entity = world.CreateEntity(entityName);
		CameraComponent cam{};
		cam.Type = CameraType::Perspective;
		cam.FovYDegrees = fovYDegrees;
		cam.NearClip = nearClip;
		cam.FarClip = farClip;
		cam.IsPrimary = isPrimary;
		entity.AddComponent<CameraComponent>(cam);
		return entity;
	}
}
