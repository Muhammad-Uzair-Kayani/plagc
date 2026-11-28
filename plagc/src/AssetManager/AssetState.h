#pragma once
#include <atomic>
#include <memory>
#include <utility>

namespace plagc
{
	enum class AssetState
	{
		Unloaded, Requested, Loading, Ready, Failed, ReleaseRequested
	};

	using AssetStateRef = std::shared_ptr<std::atomic<AssetState>>;

	// Shared status, not a reference to ResourceFactory. Safe if the factory dies
	// before a queued command is discarded. Only lifecycle commands use this.
	class AssetOperation
	{
	public:
		explicit AssetOperation(AssetStateRef state = {}, bool release = false) noexcept
			: m_State(std::move(state)), m_Release(release) {}
		AssetOperation(const AssetOperation&) = delete;
		AssetOperation& operator=(const AssetOperation&) = delete;
		~AssetOperation()
		{
			if (!m_Finished)
				Set(m_Release ? AssetState::Ready : AssetState::Failed);
		}

		template<typename F>
		void Execute(F&& operation)
		{
			if (!m_Release) Set(AssetState::Loading);
			try
			{
				std::forward<F>(operation)();
				m_Finished = true;
				Set(m_Release ? AssetState::Unloaded : AssetState::Ready);
			}
			catch (...)
			{
				m_Finished = true;
				Set(m_Release ? AssetState::Ready : AssetState::Failed);
				throw;
			}
		}

	private:
		void Set(AssetState state) noexcept
		{
			if (m_State) m_State->store(state, std::memory_order_release);
		}
		AssetStateRef m_State;
		bool m_Release = false;
		bool m_Finished = false;
	};
}
