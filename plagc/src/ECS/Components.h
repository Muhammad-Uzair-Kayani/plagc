#pragma once
#include <entt/entt.hpp>
#include <string>

namespace plagc
{
	struct Vector3
	{
		float X = 0.0f;
		float Y = 0.0f;
		float Z = 0.0f;
	};

	struct Quaternion
	{
		float W = 1.0f;
		float X = 0.0f;
		float Y = 0.0f;
		float Z = 0.0f;
	};

	enum class TransformPolicy { Keep, Remove };

	struct ScoreComponent { int Value = 0; };
	struct TimerComponent { float RemainingSeconds = 0.0f; };

	// 1. Optional Debug / Lookup Name (Used on ECS side for GetEntityByName)
	struct NameComponent
	{
		std::string Name;
	};

	// 2. Spatial State (Syncs to Ogre SceneNode via OgreRenderBridge)
	struct TransformComponent
	{
		Quaternion Orientation{};
		Vector3 Position{};
		Vector3 Scale{ 1.0f, 1.0f, 1.0f };
	};

	// 3. Optional Scene Graph Hierarchy Link (Attach only to child entities)
	struct ParentComponent
	{
		entt::entity Parent = entt::null;
	};

}
