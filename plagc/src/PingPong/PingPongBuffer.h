#pragma once
#include "RenderFrame.h"

namespace plagc
{

	class PingPongBuffer
	{
	public:

		RenderFrame& GetWriteIndex() noexcept { return m_RenderFrame; }
		RenderFrame& GetReadIndex() noexcept { return m_RenderFrame; }

	private:

		RenderFrame m_RenderFrame;


	};

}