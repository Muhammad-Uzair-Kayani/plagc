#pragma once
#include "Components.h"
#include "Entity.h"

#include <entt/entt.hpp>
#include <string>
#include <unordered_map>

namespace plagc
{
	class World
	{
	public:
		World() = default;
		~World() = default;

		World(const World&) = delete;
		World& operator=(const World&) = delete;

		Entity CreateEntity(const std::string& name = "");
		void DestroyEntity(Entity entity);
		Entity GetEntityByName(const std::string& name);
		void SetParent(Entity child, Entity parent);

		entt::registry& GetRegistry() { return m_Registry; }
		const entt::registry& GetRegistry() const { return m_Registry; }

	private:
		entt::registry m_Registry;
		std::unordered_map<std::string, entt::entity> m_EntitiesByName;
	};
}
