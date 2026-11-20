#pragma once

#include "AvatarLink.h"

// Step 5d-8, Minecraft's water as Skyrim water (docs/research/minecraft-water-in-skyrim.md). See McWater.cpp: since 0.50
// a 5 x 5 grid of 16 x 16 water pieces travels with him; the piece he is in is never switched off. McBlockCollision.cpp owns the sections and
// calls these alongside its own boxes.
namespace McWater
{
	using SectionKey = std::tuple<int, int, int>;
	// A section's water arrived (new, or sent again): a_origin is the section's corner relative to the anchor, in sixteenths.
	void SetSection(RE::PlayerCharacter* a_player, const SectionKey& a_key, const std::array<int, 3>& a_origin, const std::vector<AvatarLink::TerrainBox>& a_water);
	void DropSection(const SectionKey& a_key);
	void Shift(const RE::NiPoint3& a_delta);      // re-centring: the water data and the pieces move with him
	void Update(RE::PlayerCharacter* a_player);  // every frame while he is in the space
	void Clear();                                // the visit ends: the pieces are removed
	// TEST (TEMPORARY, plugin 0.51; owner: "double check that our water object choice is not the issue"): a row of 5 water
	// pieces edge to edge from his feet along his facing (snapped to north, east, south or west), surface 2 blocks above
	// his feet: Skyrim's own Water1024 (a_skyrims) or our 16 x 16 x 16. The log counts the frames he loses Skyrim's water
	// while inside the row, and where. Pressing again replaces the row; the visit's end removes it.
	void TestRow(RE::PlayerCharacter* a_player, bool a_skyrims);
}
