#pragma once

namespace plagc
{

	class Command
	{
	public:

		Command() = default;
		virtual ~Command() = default;

		virtual void Execute() = 0;

	protected:



	private:


	};

	

}