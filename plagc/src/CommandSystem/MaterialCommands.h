#pragma once
#include "Command.h"

#include <string>
#include <utility>

namespace plagc
{
	class InitializeMaterialSystemCommand final : public Command
	{
	public:
		explicit InitializeMaterialSystemCommand(std::string hlmsPath) : m_HlmsPath(std::move(hlmsPath)) {}

		void Execute(RenderContext& context) override
		{
			context.InitializeMaterialSystem(m_HlmsPath);
		}

	private:
		std::string m_HlmsPath;
	};
}
