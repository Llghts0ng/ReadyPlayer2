#pragma once

// Step 5e-2, combat at Minecraft's pace: while Minecraft moves Steve in Skyrim, Minecraft's combat decides his hits on
// Skyrim's people and his own health. See SteveCombat.cpp.
namespace SteveCombat
{
	void Install();                                           // after game data loads
	void Update(RE::PlayerCharacter* a_player, float a_delta);  // every frame, after the puppet (StevePuppet.cpp)
	// Step 6d-3: Skyrim's own hit code (found and checked in Install), shared with the Dragonborn's visit (McMobs.cpp).
	// False: not found for this game version; nothing is done.
	bool HitCodeReady();
	void ConstructHitData(RE::HitData* a_out);
	void ProcessHit(RE::Actor* a_victim, RE::HitData& a_hit);
}
