#pragma once
#include <cstdint>
#include <string>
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

	// Length-prefix the group to avoid ambiguous delimiter-containing names.
	inline std::string MakeResourceKey(std::string_view kind, const std::string& name, const std::string& group)
	{
		return std::string(kind) + ":" + std::to_string(group.size()) + ":" + group + name;
	}
}
