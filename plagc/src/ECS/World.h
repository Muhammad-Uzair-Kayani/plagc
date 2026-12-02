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

		TransformComponent& AddTransformComponent(Entity entity);
		void RemoveTransformComponent(Entity entity);
		ScoreComponent& AddScoreComponent(Entity entity, int value = 0, TransformPolicy policy = TransformPolicy::Keep);
		TimerComponent& AddTimerComponent(Entity entity, float seconds = 0, TransformPolicy policy = TransformPolicy::Keep);
		const MeshComponent& AddMeshComponent(Entity entity, ResourceHandle mesh, MaterialHandle material = InvalidMaterial, bool castShadows = true);
		const CameraComponent& AddCameraComponent(Entity entity, float fov = 60, float nearClip = 0.1f, float farClip = 1000, bool primary = true);
		const LightComponent& AddLightComponent(Entity entity, LightType type, const LightColor& color, float power = 1, float range = 50);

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
		void RequireEntity(Entity entity) const;
		template<class T, class... Args> T& AddLogic(Entity, TransformPolicy, Args&&...);
		template<class T, class F> const T& AddSpatial(Entity, F);
		template<class F> Entity CreateWith(const std::string&, F);
		std::unordered_map<entt::entity, TransformComponent> m_RenderStates;
		entt::registry m_Registry;
		std::unordered_map<std::string, entt::entity> m_EntitiesByName;
	};
}
