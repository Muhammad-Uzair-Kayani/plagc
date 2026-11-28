#pragma once
#include "CommandAllocation.h"
#include "RenderContext.h"

namespace plagc
{

	class Command : public CommandAllocation
	{
	public:

		Command() = default;
		virtual ~Command() = default;

		virtual void Execute(RenderContext& context) = 0;

	protected:



	private:


	};

	

}