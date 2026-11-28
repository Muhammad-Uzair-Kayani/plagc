#include <plagc.h>
#include "AssetManager/ResourceFactory.h"
#include "AssetManager/SceneFactory.h"
#include "ECS/World.h"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <numbers>

class SandboxApp final : public plagc::Application
{
public:

	SandboxApp()
	{
		CLIENT_INFO("Sandbox initialized");

		const std::filesystem::path mediaPath = R"(Media)";
		auto& resources = plagc::ResourceFactory::Get();
		auto& scenes = plagc::SceneFactory::Get();

		// 1. Initialize materials and assign a scene to Application's World.
		resources.InitializeMaterialSystem(mediaPath.string());
		const auto scene = scenes.CreateScene("Sandbox.Main", 1u);
		m_World.SetScene(scene);

		// 2. Register resource directories and request the shared mesh and textures.
		resources.AddResourceLocation(
			(mediaPath / "packs" / "DebugPack").string(), "DemoMeshes");
		resources.AddResourceLocation(
			(mediaPath / "materials" / "textures").string(), "DemoTextures");

		const auto cubeMesh = resources.CreateMesh("Cube_d.mesh", "DemoMeshes");
		resources.CreateTexture("Panels_Diffuse.png", "DemoTextures", plagc::TextureUsage::ColorSRGB);
		resources.CreateTexture("Panels_Normal_Tangent.png", "DemoTextures", plagc::TextureUsage::Normal);

		// 3. Solid-colour PBS metal and floor.
		const auto metalMaterial = resources.CreateMaterial(plagc::MaterialType::PBS, "Sandbox.Metal");
		const auto floorMaterial = resources.CreateMaterial(plagc::MaterialType::PBS, "Sandbox.Floor");

		resources.SetMaterialColor(floorMaterial, { 0.85f, 0.72f, 0.42f, 1.0f });
		resources.SetMaterialColor(metalMaterial, { 0.85f, 0.72f, 0.42f, 1.0f });
		resources.SetMaterialMetalness(metalMaterial, 0.9f);
		resources.SetMaterialRoughness(metalMaterial, 0.1f);

		// 4. PBS material with diffuse and normal textures.
		const auto normalMaterial = resources.CreateMaterial(plagc::MaterialType::PBS, "Sandbox.NormalMapped");
		resources.SetMaterialColor(normalMaterial, { 1.0f, 1.0f, 1.0f, 1.0f });
		resources.SetMaterialMetalness(normalMaterial, 0.05f);
		resources.SetMaterialRoughness(normalMaterial, 0.45f);
		resources.SetMaterialTexture(normalMaterial, plagc::MaterialTexture::BaseColor, "Panels_Diffuse.png");
		resources.SetMaterialTexture(normalMaterial, plagc::MaterialTexture::Normal, "Panels_Normal_Tangent.png");

		// 5. World creates entities and requests their scene objects via SceneFactory.
		m_MetalEntity = m_World.CreateMeshEntity("MetalCube", cubeMesh, metalMaterial);
		m_MetalEntity.GetComponent<plagc::TransformComponent>().Position = { -2.1f, 0.0f, 0.0f };

		auto floor = m_World.CreateMeshEntity("Floor", cubeMesh, floorMaterial);
		auto& floorTransform = floor.GetComponent<plagc::TransformComponent>();
		floorTransform.Position = { 0.0f, -3.0f, 0.0f };
		floorTransform.Scale = { 5.0f, 0.5f, 5.0f };

		m_NormalEntity = m_World.CreateMeshEntity("NormalCube", cubeMesh, normalMaterial);
		m_NormalEntity.GetComponent<plagc::TransformComponent>().Position = { 2.1f, 0.0f, 0.0f };

		// 6. Camera: same perspective, position and look direction as the original.
		auto camera = m_World.CreateCameraEntity("MainCamera", 60.0f, 0.1f, 100.0f, true);
		auto& cameraTransform = camera.GetComponent<plagc::TransformComponent>();
		cameraTransform.Position = { 0.0f, 2.0f, 12.0f };
		cameraTransform.Orientation = LookDirection(0.0f, -2.0f, -12.0f);

		// 7. Directional light: same colour, power and direction.
		auto light = m_World.CreateDirectionalLightEntity("directional.light", { 1.0f, 1.0f, 1.0f }, 10.0f);
		light.GetComponent<plagc::TransformComponent>().Orientation = LookDirection(-0.5f, -1.0f, -0.5f);
		// Current SceneFactory does not expose a light cast-shadow setter.
		// The backend's default cast-shadow setting is used for this test.

		// 8. Preserve the original shadow workspace configuration.
		plagc::WorkspaceConfig workspace;
		workspace.Shadows = plagc::ShadowSettings{};
		workspace.Shadows->DirectionalResolution = 512;
		workspace.Shadows->PssmSplits = 2;
		workspace.Shadows->Filter = plagc::ShadowFilter::PCF_2x2;
		workspace.Shadows->MaxSpotLights = 0;
		workspace.Shadows->MaxPointLights = 0;

		// The creation commands and camera binding execute in FIFO order.
		// Application then synchronizes World before the renderer draws.
		scenes.SetActiveScene(scene, "MainCamera", workspace);

		m_LastUpdate = std::chrono::steady_clock::now();
	}

	~SandboxApp() override = default;

private:
	// Match Ogre's yaw(Y) * pitch(X) rotation order; angles are in radians.
	static plagc::Quaternion YawPitch(float yaw, float pitch)
	{
		const float cy = std::cos(yaw * 0.5f);
		const float sy = std::sin(yaw * 0.5f);
		const float cp = std::cos(pitch * 0.5f);
		const float sp = std::sin(pitch * 0.5f);
		return { cy * cp, cy * sp, sy * cp, -sy * sp };
	}

	// World interprets camera and light orientation as rotated local -Z.
	static plagc::Quaternion LookDirection(float x, float y, float z)
	{
		return YawPitch(std::atan2(-x, -z), std::atan2(y, std::hypot(x, z)));
	}

	void OnUpdate() override
	{
		const auto now = std::chrono::steady_clock::now();
		const float dt = std::chrono::duration<float>(now - m_LastUpdate).count();
		CLIENT_INFO("FrameTime: {}", dt);
		m_LastUpdate = now;

		m_Elapsed += dt;
		m_Rotation = std::fmod(m_Rotation + 50.0f * dt, 360.0f);
		const float scale = 1.0f + 0.30f * std::sin(m_Elapsed * 2.0f);
		const float radians = m_Rotation * std::numbers::pi_v<float> / 180.0f;
		const auto orientation = YawPitch(radians, radians * 0.5f);

		// Only modify ECS data. Application calls World::OnUpdate().
		auto& metal = m_MetalEntity.GetComponent<plagc::TransformComponent>();
		metal.Orientation = orientation;
		metal.Scale = { scale, scale, scale };

		auto& normal = m_NormalEntity.GetComponent<plagc::TransformComponent>();
		normal.Orientation = orientation;
		normal.Scale = { scale, scale, scale };
	}

	plagc::Entity m_MetalEntity;
	plagc::Entity m_NormalEntity;
	std::chrono::steady_clock::time_point m_LastUpdate{};
	float m_Elapsed = 0.0f;
	float m_Rotation = 0.0f;
};

Owner<plagc::Application> plagc::CreateApplication()
{
	return MakeUnique<SandboxApp>();
}
