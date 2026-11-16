#pragma once

// Step 5e-2, combat at Minecraft's pace: while Minecraft moves Steve in Skyrim, Minecraft's combat decides his hits on
// Skyrim's people and his own health. See SteveCombat.cpp.
namespace SteveCombat
{
	void Install();                                           // after game data loads
	void Update(RE::PlayerCharacter* a_player, float a_delta);  // every frame, after the puppet (StevePuppet.cpp)
}
