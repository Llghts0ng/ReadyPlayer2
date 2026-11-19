#pragma once

#include "AvatarLink.h"

// Step 5d-8, Minecraft's water as Skyrim water (plan: docs/research/minecraft-water-in-skyrim.md). See McWater.cpp.
// McBlockCollision.cpp owns the sections and calls these alongside its own boxes.
namespace McWater
{
	using SectionKey = std::tuple<int, int, int>;
	// A section's water arrived (new, or sent again): a_origin is the section's corner relative to the anchor, in sixteenths.
	void SetSection(RE::PlayerCharacter* a_player, const SectionKey& a_key, const std::array<int, 3>& a_origin, const std::vector<AvatarLink::TerrainBox>& a_water);
	void DropSection(const SectionKey& a_key);
	void Shift(const RE::NiPoint3& a_delta);      // re-centring: every water object moves with him, in the same frame
	void Update(RE::PlayerCharacter* a_player);  // every frame while he is in the space: retries and the swim log
	void Clear();                                // the visit ends: the water objects are removed
	// TEST (TEMPORARY, after the owner's failed tests of 0.41 and 0.42): P places one of our 4 x 4 x 2 water pieces in front
	// of him (as in 5d-8a, which worked); Shift+P places Skyrim's own Water1024 piece. Both stay until the visit ends.
	void TestPool(RE::PlayerCharacter* a_player, bool a_skyrims);
}
