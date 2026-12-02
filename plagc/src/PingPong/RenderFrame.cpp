#include "pch.h"
#include "RenderFrame.h"
#include "CommandSystem/CommandAllocator.h"
#include "CommandSystem/SubmitOverlayCommand.h"
#include <stdexcept>

namespace plagc
{
	RenderFrame::RenderFrame() = default;
	RenderFrame::~RenderFrame() = default;

    void RenderFrame::SubmitOverlay(OverlayFrame frame)
    {
        auto& allocator = CommandAllocator::Get();
        auto* command = allocator.Allocate<SubmitOverlayCommand>(std::move(frame));
        try
        {
            if (!PushCommand(command))
                throw std::runtime_error("Render command queue is full");
        }
        catch (...)
        {
            allocator.DeAllocate(command);
            throw;
        }
    }

	bool RenderFrame::PushCommand(Command* command)
	{
		if (!command) return false;
		std::lock_guard lock(m_Mutex);
		if (!m_CommadQueue.EnQueue(std::move(command)))
			return false;
		m_Size.fetch_add(1, std::memory_order_release);
		return true;
	}

	bool RenderFrame::PopCommand(Command*& command)
	{
		std::lock_guard lock(m_Mutex);
		if (!m_CommadQueue.Try_Pop(command))
		{
			command = nullptr;
			return false;
		}
		m_Size.fetch_sub(1, std::memory_order_release);
		return true;
	}
}
