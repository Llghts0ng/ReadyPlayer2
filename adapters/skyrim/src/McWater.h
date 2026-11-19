#pragma once

// Step 5d-8, Minecraft's water as Skyrim water (plan: docs/research/minecraft-water-in-skyrim.md). See McWater.cpp.
namespace McWater
{
	// Step 5d-8a test (P key while on Minecraft's terrain): a 4 x 4 block, 2 block deep pool in front of him, or switch it
	// off, or move it in front of him again (the pool of reused water objects: never removed while he plays).
	void TogglePool(RE::PlayerCharacter* a_player);
	void Update(RE::PlayerCharacter* a_player);  // every frame while he is in the space: the swim log
	void Clear();                                // the visit ends: the water objects are removed
}
