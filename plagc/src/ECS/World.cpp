#include "pch.h"
#include "World.h"

namespace plagc
{
	Entity World::CreateEntity(const std::string& name)
	{
		entt::entity handle = m_Registry.create();
		Entity entity(handle, &m_Registry);

		entity.AddComponent<TransformComponent>();

		if (!name.empty())
		{
			entity.AddComponent<NameComponent>(NameComponent{ name });
			m_EntitiesByName[name] = handle;
		}

		return entity;
	}

	void World::DestroyEntity(Entity entity)
	{
		if (!entity.IsValid())
			return;

		entt::entity handle = entity.GetHandle();

		if (auto* nameComp = m_Registry.try_get<NameComponent>(handle))
		{
			m_EntitiesByName.erase(nameComp->Name);
		}

		m_Registry.destroy(handle);
	}

	Entity World::GetEntityByName(const std::string& name)
	{
		if (auto it = m_EntitiesByName.find(name); it != m_EntitiesByName.end())
		{
			if (m_Registry.valid(it->second))
				return Entity(it->second, &m_Registry);

			m_EntitiesByName.erase(it);
		}
		return Entity{};
	}

	void World::SetParent(Entity child, Entity parent)
	{
		if (!child.IsValid())
			return;

		if (!parent.IsValid())
		{
			if (child.HasComponent<ParentComponent>())
				child.RemoveComponent<ParentComponent>();
			return;
		}

		child.AddOrReplaceComponent<ParentComponent>(ParentComponent{ parent.GetHandle() });
	}
}
