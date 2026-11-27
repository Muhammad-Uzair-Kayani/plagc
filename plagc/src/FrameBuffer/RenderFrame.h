#pragma once
#include "Utility/MPSCQueue.h"
#include "Command.h"

namespace plagc
{

	class RenderFrame
	{
	public:
		RenderFrame();
		~RenderFrame();

		void PushCommand(Command*);

		Command* PopCommad();

	private:

		MPSCQueue<Command*> m_CommadQueue{4096};

	};

}