#pragma once
#include "Components.h"
#include "Entity.h"
#include "ResourceComponents.h"




#include <entt/entt.hpp>

#include <string>
#include <unordered_map>
#include <vector>



namespace plagc
{
	class World
	{
	public:
		World() = default;
		~World() = default;

		World(const World&) = delete;
		World& operator=(const World&) = delete;

		// Application owns World; client selects its scene before creating render objects.
		void SetScene(SceneHandle scene);
		SceneHandle GetScene() const noexcept { return m_Scene; }
		void OnUpdate();
		void Shutdown();

		Entity CreateEntity(const std::string& name = "");
		void DestroyEntity(Entity entity);
		Entity GetEntityByName(const std::string& name);
		void RenameEntity(Entity entity, const std::string& name);
		void SetParent(Entity child, Entity parent);
		Entity GetEntity(entt::entity handle);

		// --- 3. Entity Prefab Builders ---
		Entity CreateMeshEntity(
			const std::string& entityName,
			ResourceHandle mesh,
			MaterialHandle material,
			bool castShadows = true
		);

		Entity CreatePointLightEntity(
			const std::string& entityName,
			const LightColor& color = { 1.0f, 1.0f, 1.0f },
			float power = 1.0f,
			float range = 50.0f
		);

        Entity CreateAreaLightEntity(const std::string& entityName,const LightColor& color,
            float power=1.f,float range=100.f);

		Entity CreateDirectionalLightEntity(
			const std::string& entityName,
			const LightColor& color = { 1.0f, 1.0f, 1.0f },
			float power = 3.0f
		);

		Entity CreateCameraEntity(
			const std::string& entityName,
			float fovYDegrees = 60.0f,
			float nearClip = 0.1f,
			float farClip = 1000.0f,
			bool isPrimary = true
		);

	private:
		SceneHandle m_Scene = InvalidScene;
		struct RenderState
		{
			TransformComponent Transform;
			SceneNodeHandle Node = InvalidSceneNode;
			SceneItemHandle Item = InvalidSceneItem;
			SceneCameraHandle Camera = InvalidSceneCamera;
			SceneLightHandle Light = InvalidSceneLight;
			MaterialHandle Material = InvalidMaterial;
		};
		std::unordered_map<entt::entity, RenderState> m_RenderStates;
		entt::registry m_Registry;
		std::unordered_map<std::string, entt::entity> m_EntitiesByName;
	};
}
