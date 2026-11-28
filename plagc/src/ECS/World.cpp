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
		// Do not retarget handles belonging to another scene.
		for (const auto entity : m_Registry.view<ItemComponent>())
			if (m_Registry.get<ItemComponent>(entity).Item != InvalidSceneItem || m_Registry.get<ItemComponent>(entity).Node != InvalidSceneNode)
				throw std::logic_error("Destroy existing render entities before changing the World scene");
		for (const auto entity : m_Registry.view<CameraComponent>())
			if (m_Registry.get<CameraComponent>(entity).Handle != InvalidSceneCamera)
				throw std::logic_error("Destroy existing cameras before changing the World scene");
		for (const auto entity : m_Registry.view<LightComponent>())
			if (m_Registry.get<LightComponent>(entity).Handle != InvalidSceneLight)
				throw std::logic_error("Destroy existing lights before changing the World scene");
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

		Vector3 Forward(const Quaternion& q)
		{
			// Rotate the camera/light local -Z direction by the ECS quaternion.
			const float n = q.W*q.W + q.X*q.X + q.Y*q.Y + q.Z*q.Z;
			if (!(n > 0.0f) || !std::isfinite(n)) throw std::invalid_argument("Invalid render orientation");
			return { -2.0f * (q.X*q.Z + q.W*q.Y) / n,
				2.0f * (q.W*q.X - q.Y*q.Z) / n,
				-1.0f + 2.0f * (q.X*q.X + q.Y*q.Y) / n };
		}
	}

	void World::OnUpdate()
	{
		if (m_Scene == InvalidScene) return;
		auto& factory = SceneFactory::Get();
		const auto state = factory.GetSceneState(m_Scene);
		if (state != AssetState::Requested && state != AssetState::Loading && state != AssetState::Ready) return;

		for (const auto entity : m_Registry.view<TransformComponent>())
		{
			const auto* item = m_Registry.try_get<ItemComponent>(entity);
			const auto* camera = m_Registry.try_get<CameraComponent>(entity);
			const auto* light = m_Registry.try_get<LightComponent>(entity);
			const auto* material = m_Registry.try_get<MaterialComponent>(entity);
			RenderState current;
			current.Transform = m_Registry.get<TransformComponent>(entity);
			if (item) { current.Node = item->Node; current.Item = item->Item; }
			if (camera) current.Camera = camera->Handle;
			if (light) current.Light = light->Handle;
			if (material) current.Material = material->Material;
			if (!current.Node && !current.Item && !current.Camera && !current.Light)
			{
				m_RenderStates.erase(entity);
				continue;
			}
			const auto it = m_RenderStates.find(entity);
			const auto* previous = it == m_RenderStates.end() ? nullptr : &it->second;
			const auto& t = current.Transform;
			const bool changed = !previous || !SameTransform(previous->Transform, t);
			const auto available = [](AssetState state)
			{
				return state == AssetState::Requested || state == AssetState::Loading || state == AssetState::Ready;
			};
			// Factories now track individual object lifetimes. Do not submit updates
			// for failed or released handles; keep the existing transform path otherwise.
			if ((changed || !previous || previous->Node != current.Node || previous->Item != current.Item ||
				previous->Camera != current.Camera || previous->Light != current.Light || previous->Material != current.Material) &&
				((current.Node && !available(factory.GetNodeState(m_Scene, current.Node))) ||
				(current.Item && !available(factory.GetItemState(m_Scene, current.Item))) ||
				(current.Camera && !available(factory.GetCameraState(m_Scene, current.Camera))) ||
				(current.Light && !available(factory.GetLightState(m_Scene, current.Light)))))
			{
				m_RenderStates.erase(entity);
				continue;
			}
			const auto& p = t.Position;
			const auto& s = t.Scale;
			const auto& q = t.Orientation;
			if (current.Node && (changed || previous->Node != current.Node))
				factory.SetNodeTransform(m_Scene, current.Node, {p.X,p.Y,p.Z}, {s.X,s.Y,s.Z}, q.W,q.X,q.Y,q.Z);
			if (current.Camera && (changed || previous->Camera != current.Camera))
			{
				const auto d = Forward(q);
				factory.SetCameraTransform(m_Scene, current.Camera, {p.X,p.Y,p.Z}, {d.X,d.Y,d.Z});
			}
			if (current.Light && (changed || previous->Light != current.Light))
			{
				const auto d = Forward(q);
				factory.SetLightTransform(m_Scene, current.Light, {p.X,p.Y,p.Z}, {d.X,d.Y,d.Z});
			}
			if (current.Item && current.Material && (!previous || previous->Item != current.Item || previous->Material != current.Material))
				factory.SetMaterial(m_Scene, current.Item, current.Material);
			m_RenderStates.insert_or_assign(entity, current);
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
			entity.AddComponent<TransformComponent>();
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
				if (auto* item = m_Registry.try_get<ItemComponent>(handle))
				{
					if (item->Item && item->Node) factory.DestroyMesh(m_Scene, item->Item, item->Node);
					else if (item->Item) factory.DestroyItem(m_Scene, item->Item);
					else if (item->Node) factory.DestroyNode(m_Scene, item->Node);
					item->Item = InvalidSceneItem;
					item->Node = InvalidSceneNode;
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

	Entity World::CreateMeshEntity(const std::string& entityName, ResourceHandle mesh, MaterialHandle material, bool castShadows)
	{
		if (m_Scene == InvalidScene) throw std::logic_error("Assign a scene to World first");
		auto entity = CreateEntity(entityName);
		try
		{
			auto& item = entity.AddComponent<ItemComponent>(ItemComponent{
				.Mesh = mesh,
				.CastShadows = castShadows,
				.Visible = true
				});
			entity.AddComponent<MaterialComponent>(MaterialComponent{ .Material = material });
			const auto handles = SceneFactory::Get().CreateMeshItem(m_Scene, entityName, mesh, material, castShadows);
			item.Node = handles.Node;
			item.Item = handles.Item;
		}
		catch (...) { DestroyEntity(entity); throw; }
		return entity;
	}

	Entity World::CreatePointLightEntity(const std::string& entityName, const LightColor& color, float power, float range)
	{
		if (m_Scene == InvalidScene) throw std::logic_error("Assign a scene to World first");
		Entity entity = CreateEntity(entityName);
		try
		{
			LightComponent light{};
			light.Type = LightType::Point;
			light.DiffuseColor = color;
			light.SpecularColor = color;
			light.PowerScale = power;
			light.Attenuation.Range = range;
			auto& component = entity.AddComponent<LightComponent>(light);
			component.Handle = SceneFactory::Get().CreatePointLight(m_Scene, entityName, color, power, range);
		}
		catch (...) { DestroyEntity(entity); throw; }
		return entity;
	}

	Entity World::CreateDirectionalLightEntity(const std::string& entityName, const LightColor& color, float power)
	{
		if (m_Scene == InvalidScene) throw std::logic_error("Assign a scene to World first");
		Entity entity = CreateEntity(entityName);
		try
		{
			LightComponent light{};
			light.Type = LightType::Directional;
			light.DiffuseColor = color;
			light.SpecularColor = color;
			light.PowerScale = power;
			auto& component = entity.AddComponent<LightComponent>(light);
			component.Handle = SceneFactory::Get().CreateDirectionalLight(m_Scene, entityName, color, power);
		}
		catch (...) { DestroyEntity(entity); throw; }
		return entity;
	}

	Entity World::CreateCameraEntity(const std::string& entityName, float fovYDegrees, float nearClip, float farClip, bool isPrimary)
	{
		if (m_Scene == InvalidScene) throw std::logic_error("Assign a scene to World first");
		Entity entity = CreateEntity(entityName);
		try
		{
			CameraComponent cam{};
			cam.Type = CameraType::Perspective;
			cam.FovYDegrees = fovYDegrees;
			cam.NearClip = nearClip;
			cam.FarClip = farClip;
			cam.IsPrimary = isPrimary;
			auto& component = entity.AddComponent<CameraComponent>(cam);
			component.Handle = SceneFactory::Get().CreateCamera(m_Scene, entityName, fovYDegrees, nearClip, farClip);
		}
		catch (...) { DestroyEntity(entity); throw; }
		return entity;
	}

}
