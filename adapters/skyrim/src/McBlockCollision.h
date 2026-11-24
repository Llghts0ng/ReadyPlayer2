#pragma once

// Step 5d, the Dragonborn in Minecraft: Minecraft's solid blocks as real collision objects in Skyrim, so Skyrim's own
// movement walks him over Minecraft terrain. See McBlockCollision.cpp. Step 5d-7a: J takes him onto Minecraft's terrain.
namespace McBlockCollision
{
	void Install();  // after game data loads
	// Step 5d-6a fix: writes this frame's place and facing for Minecraft, at the end of the frame right after the pose, so the
	// two always belong to the same Skyrim frame.
	void PublishVisit();
	// Step 6d-1: a Minecraft position as a place in the space cell (false while he is not on Minecraft's terrain), and whether
	// the test boxes are shown (Shift+J): the mob stand-ins are shown with them.
	bool McToSpace(double a_x, double a_y, double a_z, RE::NiPoint3& a_out);
	bool BoxesVisible();
	// Launcher L2c: trips with the Dragonborn take him onto Minecraft's terrain and back (as J does); main thread.
	void SetVisiting(bool a_visiting);
	bool Visiting();
}
