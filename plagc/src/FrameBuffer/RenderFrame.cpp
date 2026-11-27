#include "pch.h"
#include "RenderFrame.h"

namespace plagc
{

	RenderFrame::RenderFrame() = default;

	RenderFrame::~RenderFrame() = default;

	void RenderFrame::PushCommand(Command* command)
	{
		m_CommadQueue.EnQueue(std::forward<Command*>(command));
	}

	plagc::Command* RenderFrame::PopCommad()
	{
		Command* command;
		m_CommadQueue.Try_Pop(command);
		return command;
	}

}