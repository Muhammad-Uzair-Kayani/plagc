#pragma once
#include "Components.h"
#include "ResourceComponents.h"
#include <entt/entt.hpp>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace plagc
{
	class World;
	class Entity
	{
	public:
		Entity() = default;

		template<typename T, typename... Args>
		T& AddComponent(Args&&... args)
		{
			static_assert(!IsManaged<T>, "Use the World component API");
			RequireValid();
			return m_Registry->emplace<T>(m_Handle, std::forward<Args>(args)...);
		}

		template<typename T, typename... Args>
		T& AddOrReplaceComponent(Args&&... args)
		{
			static_assert(!IsManaged<T>, "Use the World component API");
			RequireValid();
			return m_Registry->emplace_or_replace<T>(m_Handle, std::forward<Args>(args)...);
		}

		template<typename T>
		decltype(auto) GetComponent()
		{
			RequireValid();
			if constexpr (IsManaged<T> && !std::is_same_v<T, TransformComponent> && !std::is_same_v<T, ScoreComponent> && !std::is_same_v<T, TimerComponent>)
				return std::as_const(*m_Registry).get<T>(m_Handle);
			else
				return m_Registry->get<T>(m_Handle);
		}

		template<typename T>
		decltype(auto) GetComponent() const
		{
			RequireValid();
			return std::as_const(*m_Registry).get<T>(m_Handle);
		}

		template<typename T>
		bool HasComponent() const
		{
			return IsValid() && m_Registry->all_of<T>(m_Handle);
		}

		template<typename T>
		void RemoveComponent()
		{
			static_assert(!IsManaged<T>, "Use the World component API");
			RequireValid();
			m_Registry->remove<T>(m_Handle);
		}

		bool IsValid() const
		{
			return m_Registry != nullptr && m_Registry->valid(m_Handle);
		}

		entt::entity GetHandle() const { return m_Handle; }
		explicit operator bool() const { return IsValid(); }

		bool operator==(const Entity& other) const
		{
			return m_Handle == other.m_Handle && m_Registry == other.m_Registry;
		}

		bool operator!=(const Entity& other) const
		{
			return !(*this == other);
		}

	private:
		friend class World;
		Entity(entt::entity handle, entt::registry* registry)
			: m_Handle(handle), m_Registry(registry) {}

		template<typename T>
		static constexpr bool IsManaged = std::is_same_v<std::remove_cvref_t<T>, NameComponent> ||
			std::is_same_v<std::remove_cvref_t<T>, ParentComponent> ||
			std::is_same_v<T, TransformComponent> || std::is_same_v<T, MeshComponent> ||
			std::is_same_v<T, RenderNodeComponent> || std::is_same_v<T, CameraComponent> ||
			std::is_same_v<T, LightComponent> || std::is_same_v<T, ScoreComponent> ||
			std::is_same_v<T, TimerComponent>;

		void RequireValid() const
		{
			if (!IsValid()) throw std::runtime_error("Invalid entity");
		}

		entt::entity m_Handle = entt::null;
		entt::registry* m_Registry = nullptr;
	};
}
