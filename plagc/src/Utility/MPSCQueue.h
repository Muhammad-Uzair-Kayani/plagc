#pragma once
#include <cstddef>
#include <mutex>
#include <stdexcept>
#include <utility>
#include <vector>

namespace plagc
{
	template<typename T>
	class MPSCQueue
	{
	public:
		explicit MPSCQueue(std::size_t capacity) : m_Queue(capacity)
		{
			if (capacity == 0)
				throw std::invalid_argument("Queue cannot be of Capacity 0");
		}

		bool Try_Pop(T& e)
		{
			std::lock_guard lock(m_Mutex);
			if (m_Size == 0)
				return false;

			e = std::move(m_Queue[m_Front]);
			m_Front = (m_Front + 1) % m_Queue.size();
			--m_Size;
			return true;
		}

		bool EnQueue(T&& e)
		{
			std::lock_guard lock(m_Mutex);
			if (m_Size == m_Queue.size())
				return false; // Do not consume e on failure (EventBus relies on this).

			m_Queue[m_Rear] = std::move(e);
			m_Rear = (m_Rear + 1) % m_Queue.size();
			++m_Size;
			return true;
		}

	private:
		std::mutex m_Mutex;
		std::vector<T> m_Queue;
		std::size_t m_Front = 0;
		std::size_t m_Rear = 0;
		std::size_t m_Size = 0;
	};
}
