#pragma once

namespace plagc
{
	class CommandAllocator;

	// Publicly inherit this once in your existing Command base class.
	class CommandAllocation
	{
		friend class CommandAllocator;

	protected:
		CommandAllocation() noexcept = default;
		~CommandAllocation() = default;

		CommandAllocation(const CommandAllocation&) = delete;
		CommandAllocation& operator=(const CommandAllocation&) = delete;
		CommandAllocation(CommandAllocation&&) = delete;
		CommandAllocation& operator=(CommandAllocation&&) = delete;

	private:
		using DestroyFunction = void (*)(CommandAllocator&, CommandAllocation*) noexcept;

		CommandAllocator* m_Owner = nullptr;
		DestroyFunction m_Destroy = nullptr;
	};
}
