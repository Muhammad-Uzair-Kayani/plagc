#include "pch.h"
#include "World.h"
#include "ResourceComponents.h"
#include "AssetManager/SceneFactory.h"

#include <cmath>

#include <stdexcept>
#include <unordered_set>
#include <utility>

namespace plagc
{
	void World::SetScene(SceneHandle scene)
	{
		if (scene == m_Scene) return;
		if (!m_Registry.view<RenderNodeComponent>().empty())
			throw std::logic_error("Destroy render entities before changing scene");
		m_RenderStates.clear();
		m_Scene = scene;
	}

	void World::Shutdown()
	{
		// Backend scene lifetime belongs to the renderer, not to World.
		m_RenderStates.clear();
		m_EntitiesByName.clear();
		m_Registry.clear();
		m_Scene = InvalidScene;
	}

	namespace
	{
		bool SameTransform(const TransformComponent& a, const TransformComponent& b)
		{
			return a.Position.X == b.Position.X && a.Position.Y == b.Position.Y && a.Position.Z == b.Position.Z &&
				a.Scale.X == b.Scale.X && a.Scale.Y == b.Scale.Y && a.Scale.Z == b.Scale.Z &&
				a.Orientation.W == b.Orientation.W && a.Orientation.X == b.Orientation.X &&
				a.Orientation.Y == b.Orientation.Y && a.Orientation.Z == b.Orientation.Z;
		}

	}

	void World::OnUpdate()
	{
		auto view = m_Registry.view<const RenderNodeComponent, const TransformComponent>();
		for (auto [entity, render, transform] : view.each())
		{
			auto last = m_RenderStates.find(entity);
			if (last != m_RenderStates.end() && SameTransform(last->second, transform)) continue;
			const auto& p = transform.Position;
			const auto& s = transform.Scale;
			const auto& q = transform.Orientation;
			SceneFactory::Get().SetNodeTransform(m_Scene, render.Node, {p.X,p.Y,p.Z}, {s.X,s.Y,s.Z}, q.W,q.X,q.Y,q.Z);
			m_RenderStates.insert_or_assign(entity, transform);
		}
	}

	Entity World::CreateEntity(const std::string& name)
	{
		if (!name.empty() && m_EntitiesByName.contains(name))
			throw std::invalid_argument("Entity name already exists: " + name);
		entt::entity handle = m_Registry.create();
		Entity entity(handle, &m_Registry);
		try
		{
			AddTransformComponent(entity);
			if (!name.empty()) RenameEntity(entity, name);
		}
		catch (...)
		{
			m_Registry.destroy(handle);
			throw;
		}
		return entity;
	}

	void World::DestroyEntity(Entity entity)
	{
		if (entity.m_Registry && entity.m_Registry != &m_Registry)
			throw std::invalid_argument("Entity belongs to a different World");
		if (!entity.IsValid()) return;
		const auto handle = entity.GetHandle();

		// World requests deletion through SceneFactory, never through commands directly.
		if (m_Scene != InvalidScene)
		{
			auto& factory = SceneFactory::Get();
			const auto state = factory.GetSceneState(m_Scene);
			if (state == AssetState::Requested || state == AssetState::Loading || state == AssetState::Ready)
			{
				if (auto* mesh = m_Registry.try_get<MeshComponent>(handle); mesh && mesh->Item)
				{
					factory.DestroyItem(m_Scene, mesh->Item);
					mesh->Item = InvalidSceneItem;
				}
				if (auto* camera = m_Registry.try_get<CameraComponent>(handle); camera && camera->Handle)
				{
					factory.DestroyCamera(m_Scene, camera->Handle);
					camera->Handle = InvalidSceneCamera;
				}
				if (auto* light = m_Registry.try_get<LightComponent>(handle); light && light->Handle)
				{
					factory.DestroyLight(m_Scene, light->Handle);
					light->Handle = InvalidSceneLight;
				}
				if (auto* node = m_Registry.try_get<RenderNodeComponent>(handle); node && node->Node)
				{
					factory.DestroyNode(m_Scene, node->Node);
					node->Node = InvalidSceneNode;
				}
			}
		}
		m_RenderStates.erase(handle);

		// Detach direct children, preserving their existing local transforms.
		std::vector<entt::entity> children;
		for (const auto child : m_Registry.view<ParentComponent>())
			if (m_Registry.get<ParentComponent>(child).Parent == handle)
				children.push_back(child);
		for (const auto child : children) m_Registry.remove<ParentComponent>(child);

		if (auto* nameComp = m_Registry.try_get<NameComponent>(handle))
			m_EntitiesByName.erase(nameComp->Name);
		m_Registry.destroy(handle);
	}

	Entity World::GetEntity(entt::entity handle)
	{
		return m_Registry.valid(handle) ? Entity(handle, &m_Registry) : Entity{};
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

	void World::RenameEntity(Entity entity, const std::string& name)
	{
		if (entity.m_Registry != &m_Registry || !entity.IsValid())
			throw std::invalid_argument("Expected a valid entity in this World");
		const auto handle = entity.GetHandle();
		auto* old = m_Registry.try_get<NameComponent>(handle);
		if (old && old->Name == name) return;
		if (!name.empty() && m_EntitiesByName.contains(name))
			throw std::invalid_argument("Entity name already exists: " + name);
		if (name.empty())
		{
			if (old)
			{
				m_EntitiesByName.erase(old->Name);
				m_Registry.remove<NameComponent>(handle);
			}
			return;
		}

		// Allocate first; swap strings only after the new lookup entry succeeds.
		std::string replacement(name);
		auto [it, inserted] = m_EntitiesByName.emplace(replacement, handle);
		if (!inserted) throw std::invalid_argument("Entity name already exists: " + name);
		if (old)
		{
			old->Name.swap(replacement);
			m_EntitiesByName.erase(replacement);
		}
		else
		{
			try { m_Registry.emplace<NameComponent>(handle, NameComponent{std::move(replacement)}); }
			catch (...) { m_EntitiesByName.erase(it); throw; }
		}
	}

	void World::SetParent(Entity child, Entity parent)
	{
		if (child.m_Registry != &m_Registry || !child.IsValid())
			throw std::invalid_argument("Expected a valid child in this World");
		if (!parent.m_Registry)
		{
			m_Registry.remove<ParentComponent>(child.GetHandle());
			return;
		}
		if (parent.m_Registry != &m_Registry || !parent.IsValid())
			throw std::invalid_argument("Expected a valid parent in this World");

		std::unordered_set<entt::entity> visited;
		for (auto current = parent.GetHandle(); current != entt::null;)
		{
			if (current == child.GetHandle() || !visited.insert(current).second)
				throw std::invalid_argument("Circular entity hierarchy");
			if (!m_Registry.valid(current)) throw std::runtime_error("Invalid ancestor in entity hierarchy");
			const auto* link = m_Registry.try_get<ParentComponent>(current);
			current = link ? link->Parent : entt::null;
		}
		m_Registry.emplace_or_replace<ParentComponent>(child.GetHandle(), ParentComponent{parent.GetHandle()});
	}

	void World::RequireEntity(Entity entity) const
	{
		if (entity.m_Registry != &m_Registry || !entity.IsValid())
			throw std::invalid_argument("Expected a live entity in this World");
	}

	TransformComponent& World::AddTransformComponent(Entity entity)
	{
		RequireEntity(entity);
		return m_Registry.get_or_emplace<TransformComponent>(entity.GetHandle());
	}

	void World::RemoveTransformComponent(Entity entity)
	{
		RequireEntity(entity);
		if (entity.HasComponent<RenderNodeComponent>())
			throw std::logic_error("Render components require a transform");
		m_Registry.remove<TransformComponent>(entity.GetHandle());
	}

	template<class T, class... Args>
	T& World::AddLogic(Entity entity, TransformPolicy policy, Args&&... args)
	{
		RequireEntity(entity);
		if (entity.HasComponent<T>()) throw std::logic_error("Component already exists");
		if (policy == TransformPolicy::Remove && entity.HasComponent<RenderNodeComponent>())
			throw std::logic_error("Render components require a transform");
		auto& component = m_Registry.emplace<T>(entity.GetHandle(), std::forward<Args>(args)...);
		if (policy == TransformPolicy::Remove) m_Registry.remove<TransformComponent>(entity.GetHandle());
		return component;
	}

	ScoreComponent& World::AddScoreComponent(Entity entity, int value, TransformPolicy policy)
	{
		return AddLogic<ScoreComponent>(entity, policy, value);
	}

	TimerComponent& World::AddTimerComponent(Entity entity, float seconds, TransformPolicy policy)
	{
		return AddLogic<TimerComponent>(entity, policy, seconds);
	}

	template<class T, class F>
	const T& World::AddSpatial(Entity entity, F attach)
	{
		RequireEntity(entity);
		if (!m_Scene) throw std::logic_error("Assign a scene first");
		if (entity.HasComponent<T>()) throw std::logic_error("Component already exists");
		const auto id = entity.GetHandle();
		const auto name = entity.HasComponent<NameComponent>() ? entity.GetComponent<NameComponent>().Name :
			"Entity." + std::to_string(entt::to_integral(id));
		const bool hadTransform = entity.HasComponent<TransformComponent>();
		const bool hadNode = entity.HasComponent<RenderNodeComponent>();
		auto& component = m_Registry.emplace<T>(id);
		try
		{
			AddTransformComponent(entity);
			auto& node = m_Registry.get_or_emplace<RenderNodeComponent>(id);
			attach(component, node.Node, name);
		}
		catch (...)
		{
			m_Registry.remove<T>(id);
			if (!hadNode) m_Registry.remove<RenderNodeComponent>(id);
			if (!hadTransform) m_Registry.remove<TransformComponent>(id);
			throw;
		}
		return component;
	}

	const MeshComponent& World::AddMeshComponent(Entity entity, ResourceHandle mesh, MaterialHandle material, bool castShadows)
	{
		return AddSpatial<MeshComponent>(entity, [&](auto& component, auto& node, const auto& name) {
			component.Item = SceneFactory::Get().AttachMeshComponent(m_Scene, node, name, mesh, material, castShadows);
		});
	}

	const CameraComponent& World::AddCameraComponent(Entity entity, float fov, float nearClip, float farClip, bool primary)
	{
		return AddSpatial<CameraComponent>(entity, [&](auto& camera, auto& node, const auto& name) {
			camera.FovYDegrees = fov;
			camera.NearClip = nearClip;
			camera.FarClip = farClip;
			camera.IsPrimary = primary;
			camera.Handle = SceneFactory::Get().AttachCameraComponent(m_Scene, node, name, fov, nearClip, farClip);
		});
	}

	const LightComponent& World::AddLightComponent(Entity entity, LightType type, const LightColor& color, float power, float range)
	{
		return AddSpatial<LightComponent>(entity, [&](auto& light, auto& node, const auto& name) {
			light.Type = type;
			light.DiffuseColor = light.SpecularColor = color;
			light.PowerScale = power;
			light.Attenuation.Range = range;
			light.CastShadows = type != LightType::Area;
			light.Handle = SceneFactory::Get().AttachLightComponent(m_Scene, node, name, type, color, power, range);
		});
	}

	template<class F>
	Entity World::CreateWith(const std::string& name, F attach)
	{
		auto entity = CreateEntity(name);
		try { attach(entity); }
		catch (...) { DestroyEntity(entity); throw; }
		return entity;
	}

	Entity World::CreateMeshEntity(const std::string& name, ResourceHandle mesh, MaterialHandle material, bool castShadows)
	{
		return CreateWith(name, [&](Entity e) { AddMeshComponent(e, mesh, material, castShadows); });
	}

	Entity World::CreateCameraEntity(const std::string& name, float fov, float nearClip, float farClip, bool primary)
	{
		return CreateWith(name, [&](Entity e) { AddCameraComponent(e, fov, nearClip, farClip, primary); });
	}

	Entity World::CreatePointLightEntity(const std::string& name, const LightColor& color, float power, float range)
	{
		return CreateWith(name, [&](Entity e) { AddLightComponent(e, LightType::Point, color, power, range); });
	}

	Entity World::CreateAreaLightEntity(const std::string& name, const LightColor& color, float power, float range)
	{
		return CreateWith(name, [&](Entity e) { AddLightComponent(e, LightType::Area, color, power, range); });
	}

	Entity World::CreateDirectionalLightEntity(const std::string& name, const LightColor& color, float power)
	{
		return CreateWith(name, [&](Entity e) { AddLightComponent(e, LightType::Directional, color, power); });
	}
}
