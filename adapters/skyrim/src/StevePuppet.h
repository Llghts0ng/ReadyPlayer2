#pragma once

// Step 5e-4, Minecraft movement: while Steve is shown and Minecraft is ready, Minecraft's physics moves him and Skyrim's
// player follows as a puppet. See StevePuppet.cpp.
namespace StevePuppet
{
	void Install();                  // after game data loads
	bool Driving();                  // Minecraft moves Steve this frame
	bool Feet(RE::NiPoint3& a_out);  // where Minecraft has his feet this frame (Skyrim units); false when not Driving
	bool McSneaking();               // Minecraft's crouch, while Driving
}
