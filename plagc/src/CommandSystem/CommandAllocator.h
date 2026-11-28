#pragma once

#include "CommandAllocation.h"

#include <atomic>
#include <cstddef>
#include <exception>
#include <memory>
#include <memory_resource>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace plagc
{
	class CommandAllocator final
	{
	public:
		static void Initialize(std::size_t largestPooledBlock = 4096)
		{
			if (s_Instance) throw std::logic_error("CommandAllocator already initialized");
			s_Instance.reset(new CommandAllocator(largestPooledBlock));
		}

		static CommandAllocator& Get()
		{
			if (!s_Instance) throw std::logic_error("CommandAllocator is not initialized");
			return *s_Instance;
		}

		// Call only after all producers and the renderer have stopped.
		static void Shutdown() noexcept { s_Instance.reset(); }

		~CommandAllocator() noexcept
		{
			// All producers/consumers must have stopped before destruction.
			if (Outstanding() != 0)
				std::terminate();
		}

		CommandAllocator(const CommandAllocator&) = delete;
		CommandAllocator& operator=(const CommandAllocator&) = delete;
		CommandAllocator(CommandAllocator&&) = delete;
		CommandAllocator& operator=(CommandAllocator&&) = delete;

		template<typename T, typename... Args>
		[[nodiscard]] T* Allocate(Args&&... args)
		{
			static_assert(
				std::is_convertible_v<T*, CommandAllocation*>,
				"Command must publicly inherit CommandAllocation"
				);

			static_assert(
				requires(CommandAllocation * base) {
				static_cast<T*>(base);
			},
				"CommandAllocation must be a non-virtual base"
				);

			static_assert(
				!std::is_abstract_v<T>,
				"Cannot allocate an abstract command"
				);

			static_assert(
				std::is_constructible_v<T, Args...>,
				"Invalid command constructor arguments"
				);

			static_assert(
				std::is_nothrow_destructible_v<T>,
				"Command destructor must be accessible and noexcept"
				);

			void* memory = m_Pool.allocate(sizeof(T), alignof(T));

			T* command;

			try
			{
				command = std::construct_at(
					static_cast<T*>(memory),
					std::forward<Args>(args)...
				);
			}
			catch (...)
			{
				m_Pool.deallocate(memory, sizeof(T), alignof(T));
				throw;
			}

			auto* allocation = static_cast<CommandAllocation*>(command);

			allocation->m_Owner = this;
			allocation->m_Destroy = &Destroy<T>;

			m_Outstanding.fetch_add(1, std::memory_order_relaxed);

			return command;
		}

		// Accepts a derived pointer or the existing Command base pointer.
		// Ownership must be exclusive; double-free and stale pointers are invalid.
		void DeAllocate(CommandAllocation* command) noexcept
		{
			if (!command)
				return;

			if (command->m_Owner != this || !command->m_Destroy)
				std::terminate();

			auto destroy = command->m_Destroy;
			destroy(*this, command);
		}

		[[nodiscard]] std::size_t Outstanding() const noexcept
		{
			return m_Outstanding.load(std::memory_order_relaxed);
		}

	private:
		// This is a pooling threshold, NOT a maximum command size.
		explicit CommandAllocator(std::size_t largestPooledBlock = 4096)
			: m_Pool(std::pmr::pool_options{ 0, largestPooledBlock }) {
		}


		inline static std::unique_ptr<CommandAllocator> s_Instance;

		template<typename T>
		static void Destroy(CommandAllocator& allocator,
			CommandAllocation* allocation) noexcept
		{
			// Recover the exact derived type, including base pointer adjustment.
			T* command = static_cast<T*>(allocation);
			void* memory = static_cast<void*>(command);
			std::destroy_at(command);
			allocator.m_Pool.deallocate(memory, sizeof(T), alignof(T));
			allocator.m_Outstanding.fetch_sub(1, std::memory_order_relaxed);
		}

		std::pmr::synchronized_pool_resource m_Pool;
		std::atomic<std::size_t> m_Outstanding{ 0 };
	};
}
