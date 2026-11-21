#pragma once

// Step 6d-1: invisible Skyrim stand-ins for the Minecraft mobs near the visiting Dragonborn. See McMobs.cpp.
namespace McMobs
{
	void Update(RE::PlayerCharacter* a_player);  // each frame while he is on Minecraft's terrain (McBlockCollision)
	void Clear();                                // the visit ends: every stand-in is removed
}
