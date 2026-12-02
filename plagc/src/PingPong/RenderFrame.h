#pragma once
#include "Utility/MPSCQueue.h"
#include "CommandSystem/Command.h"

#include <atomic>
#include <cstdint>
#include <mutex>
#include <new>

namespace plagc
{
	struct OverlayFrame;
	class RenderFrame
	{
	public:
		RenderFrame();
		~RenderFrame();

		bool IsEmpty() const noexcept { return m_Size.load(std::memory_order_acquire) == 0; }
		void SubmitOverlay(OverlayFrame frame);
		bool PushCommand(Command* command);
		bool PopCommand(Command*& command);
		// Compatibility with existing spelling.
		bool PopCommad(Command*& command) { return PopCommand(command); }

	private:
		std::mutex m_Mutex; // Keeps the frame counter synchronized with queue operations.
		MPSCQueue<Command*> m_CommadQueue{4096};
		alignas(std::hardware_destructive_interference_size) std::atomic<std::uint32_t> m_Size{0};
	};
}
