#pragma once
#include <entt/entt.hpp>
#include <utility>

namespace plagc
{
	class Entity
	{
	public:
		Entity() = default;
		Entity(entt::entity handle, entt::registry* registry)
			: m_Handle(handle), m_Registry(registry) {
		}

		template<typename T, typename... Args>
		T& AddComponent(Args&&... args)
		{
			return m_Registry->emplace<T>(m_Handle, std::forward<Args>(args)...);
		}

		template<typename T, typename... Args>
		T& AddOrReplaceComponent(Args&&... args)
		{
			return m_Registry->emplace_or_replace<T>(m_Handle, std::forward<Args>(args)...);
		}

		template<typename T>
		T& GetComponent()
		{
			return m_Registry->get<T>(m_Handle);
		}

		template<typename T>
		const T& GetComponent() const
		{
			return m_Registry->get<T>(m_Handle);
		}

		template<typename T>
		bool HasComponent() const
		{
			return m_Registry->all_of<T>(m_Handle);
		}

		template<typename T>
		void RemoveComponent()
		{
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
		entt::entity m_Handle = entt::null;
		entt::registry* m_Registry = nullptr;
	};
}
