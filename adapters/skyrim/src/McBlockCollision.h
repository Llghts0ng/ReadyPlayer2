#pragma once

// Step 5d, the Dragonborn in Minecraft: Minecraft's solid blocks as surfaces in Skyrim's character physics, so Skyrim's
// own movement walks him over Minecraft terrain. See McBlockCollision.cpp. Starts as the go/no-go test (J key).
namespace McBlockCollision
{
	void Install();  // after game data loads
}
