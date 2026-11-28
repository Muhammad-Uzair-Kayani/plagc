#pragma once
#include <entt/entt.hpp>

#include "AssetManager/SceneHandle.h"
#include "Contracts/RenderSystem/Light.h"
#include "Contracts/RenderSystem/ResourceManager.h"
#include "Contracts/RenderSystem/MaterialSystem.h"

namespace plagc
{
	// 4. Renderable Mesh Instance (renderer owns the actual object)
	struct ItemComponent
	{
		ResourceHandle Mesh = InvalidResource;
		bool CastShadows = true;
		bool Visible = true;
		SceneNodeHandle Node = InvalidSceneNode;
		SceneItemHandle Item = InvalidSceneItem;
	};

	// 5. Surface Material (Textures & PBR properties live inside MaterialSystem under this handle)
	struct MaterialComponent
	{
		MaterialHandle Material = InvalidMaterial;
	};

	// 6. Light Emitter (renderer owns the actual object)
	struct LightComponent
	{
		LightType Type = LightType::Point;

		LightColor DiffuseColor{ 1.0f, 1.0f, 1.0f };
		LightColor SpecularColor{ 1.0f, 1.0f, 1.0f };
		float PowerScale = 1.0f;

		bool CastShadows = true;
		bool Visible = true;

		AttenuationProperties Attenuation{};

		float SpotInnerAngleDegrees = 30.0f;
		float SpotOuterAngleDegrees = 40.0f;
		float SpotFalloff = 1.0f;
		SceneLightHandle Handle = InvalidSceneLight;
	};

	// 7. Camera Viewpoint (renderer owns the actual object)
	enum class CameraType
	{
		Orthographic,
		Perspective
	};

	struct CameraComponent
	{
		CameraType Type = CameraType::Perspective;

		float FovYDegrees = 60.0f;
		float OrthoWidth = 10.0f;
		float OrthoHeight = 10.0f;
		float NearClip = 0.1f;
		float FarClip = 1000.0f;
		float AspectRatio = 16.0f / 9.0f;
		bool AutoAspectRatio = true;

		int RenderOrder = 0;
		bool IsPrimary = true;
		SceneCameraHandle Handle = InvalidSceneCamera;
	};
}