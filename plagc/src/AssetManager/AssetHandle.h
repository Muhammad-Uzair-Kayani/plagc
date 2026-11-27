#pragma once
#pragma once
#include <cstdint>
#include <string_view>

namespace plagc
{
	constexpr std::uint64_t MakeAssetHandle(std::string_view key)
	{
		std::uint64_t hash = 14695981039346656037ULL;
		for (unsigned char c : key)
		{
			hash ^= c;
			hash *= 1099511628211ULL;
		}
		return hash == 0 ? 1 : hash;
	}
}
