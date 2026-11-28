#include <plagc.h>
#include "AssetManager/ResourceFactory.h"
#include "AssetManager/SceneFactory.h"
#include "ECS/World.h"
#include "CameraController.h"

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

		resources.InitializeMaterialSystem(mediaPath.string());
		const auto scene = scenes.CreateScene("Sandbox.Main", 1u);
		m_World.SetScene(scene);

		resources.AddResourceLocation(
			(mediaPath / "packs" / "DebugPack").string(), "DemoMeshes");
		resources.AddResourceLocation(
			(mediaPath / "materials" / "textures").string(), "DemoTextures");

		const auto cubeMesh = resources.CreateMesh("Sphere1000.mesh", "DemoMeshes");

		// Shiny metallic cube. Assign your own texture here if desired.
		const auto metalMaterial = resources.CreateMaterial(plagc::MaterialType::PBS, "Sandbox.Metal");
		resources.SetMaterialColor(metalMaterial, { 0.85f, 0.85f, 0.85f, 1.0f });
		resources.SetMaterialMetalness(metalMaterial, 0.9f);
		resources.SetMaterialRoughness(metalMaterial, 0.1f);

		// Original floor.
		const auto floorMaterial = resources.CreateMaterial(plagc::MaterialType::PBS, "Sandbox.Floor");
		resources.SetMaterialColor(floorMaterial, { 0.85f, 0.72f, 0.42f, 1.0f });

		auto floor = m_World.CreateMeshEntity("Floor", cubeMesh, floorMaterial);
		auto& floorTransform = floor.GetComponent<plagc::TransformComponent>();
		floorTransform.Position = { 0.0f, -3.0f, 0.0f };
		floorTransform.Scale = { 5.0f, 0.5f, 5.0f };

		// Single cube orbiting the center of the floor.
		m_MetalEntity = m_World.CreateMeshEntity("MetalCube", cubeMesh, metalMaterial);
		m_MetalEntity.GetComponent<plagc::TransformComponent>().Position =
		{ OrbitRadius, OrbitHeight, 0.0f };

		// Standalone camera: controller submits commands without ECS synchronization.
		const auto cameraHandle = scenes.CreateCamera(scene, "MainCamera", 60.0f, 0.1f, 100.0f);
		m_CameraController.Initialize(scene, cameraHandle,
			{ 0.0f, 2.0f, 12.0f }, { 0.0f, -2.0f, -12.0f });

		// Original directional light.
		auto light = m_World.CreateDirectionalLightEntity("directional.light", { 1.0f, 1.0f, 1.0f }, 10.0f);
		light.GetComponent<plagc::TransformComponent>().Orientation = LookDirection(-0.5f, -1.0f, -0.5f);

		// Original shadow workspace configuration.
		plagc::WorkspaceConfig workspace;
		workspace.Shadows = plagc::ShadowSettings{};
		workspace.Shadows->DirectionalResolution = 512;
		workspace.Shadows->PssmSplits = 2;
		workspace.Shadows->Filter = plagc::ShadowFilter::PCF_2x2;
		workspace.Shadows->MaxSpotLights = 0;
		workspace.Shadows->MaxPointLights = 0;

		scenes.SetActiveScene(scene, cameraHandle, workspace);

		m_LastUpdate = std::chrono::steady_clock::now();
	}

	~SandboxApp() override = default;

private:
	static constexpr float OrbitRadius = 2.5f;
	static constexpr float OrbitHeight = 0.5f;
	static constexpr float OrbitSpeed = 50.0f * std::numbers::pi_v<float> / 180.0f;

	static plagc::Quaternion YawPitch(float yaw, float pitch)
	{
		const float cy = std::cos(yaw * 0.5f);
		const float sy = std::sin(yaw * 0.5f);
		const float cp = std::cos(pitch * 0.5f);
		const float sp = std::sin(pitch * 0.5f);
		return { cy * cp, cy * sp, sy * cp, -sy * sp };
	}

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

		m_CameraController.OnUpdate(dt);

		m_OrbitAngle = std::fmod(m_OrbitAngle + OrbitSpeed * dt, 2.0f * std::numbers::pi_v<float>);

		auto& transform = m_MetalEntity.GetComponent<plagc::TransformComponent>();
		transform.Position = {
			OrbitRadius * std::cos(m_OrbitAngle),
			OrbitHeight,
			OrbitRadius * std::sin(m_OrbitAngle)
		};
	}

	CameraController m_CameraController;
	plagc::Entity m_MetalEntity;
	std::chrono::steady_clock::time_point m_LastUpdate{};
	float m_OrbitAngle = 0.0f;
};

Owner<plagc::Application> plagc::CreateApplication()
{
	return MakeUnique<SandboxApp>();
}
