#pragma once
#include <entt/entt.hpp>

#include "Contracts/RenderSystem/Light.h"
#include "Contracts/RenderSystem/ResourceManager.h"
#include "Contracts/RenderSystem/MaterialSystem.h"

namespace plagc
{
	// 4. Renderable Mesh Instance (OgreRenderBridge owns the live SceneItemHandle)
	struct ItemComponent
	{
		ResourceHandle Mesh = InvalidResource;
		bool CastShadows = true;
		bool Visible = true;
	};

	// 5. Surface Material (Textures & PBR properties live inside MaterialSystem under this handle)
	struct MaterialComponent
	{
		MaterialHandle Material = InvalidMaterial;
	};

	// 6. Light Emitter (OgreRenderBridge owns the live Light* pointer)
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
	};

	// 7. Camera Viewpoint (OgreRenderBridge owns the live Camera* pointer)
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
	};
}