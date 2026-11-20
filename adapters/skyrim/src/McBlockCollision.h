#pragma once

// Step 5d, the Dragonborn in Minecraft: Minecraft's solid blocks as real collision objects in Skyrim, so Skyrim's own
// movement walks him over Minecraft terrain. See McBlockCollision.cpp. Step 5d-7a: J takes him onto Minecraft's terrain.
namespace McBlockCollision
{
	void Install();  // after game data loads
	// Step 5d-6a fix: writes this frame's place and facing for Minecraft, at the end of the frame right after the pose, so the
	// two always belong to the same Skyrim frame.
	void PublishVisit();
}
