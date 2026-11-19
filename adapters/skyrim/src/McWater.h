#pragma once

#include "AvatarLink.h"

// Step 5d-8, Minecraft's water as Skyrim water (docs/research/minecraft-water-in-skyrim.md). See McWater.cpp: since 0.45
// no water objects; Skyrim is told the water's height under him every frame. McBlockCollision.cpp owns the sections and
// calls these alongside its own boxes.
namespace McWater
{
	using SectionKey = std::tuple<int, int, int>;
	// A section's water arrived (new, or sent again): a_origin is the section's corner relative to the anchor, in sixteenths.
	void SetSection(RE::PlayerCharacter* a_player, const SectionKey& a_key, const std::array<int, 3>& a_origin, const std::vector<AvatarLink::TerrainBox>& a_water);
	void DropSection(const SectionKey& a_key);
	void Shift(const RE::NiPoint3& a_delta);      // re-centring: the sections' corners move with him
	void Update(RE::PlayerCharacter* a_player);  // every frame while he is in the space: tells Skyrim about the water
	void Clear();                                // the visit ends
}
