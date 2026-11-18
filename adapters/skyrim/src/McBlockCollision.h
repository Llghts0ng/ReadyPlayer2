#pragma once

// Step 5d, the Dragonborn in Minecraft: Minecraft's solid blocks as real collision objects in Skyrim, so Skyrim's own
// movement walks him over Minecraft terrain. See McBlockCollision.cpp. For now only the J-key test structure.
namespace McBlockCollision
{
	void Install();  // after game data loads
}
