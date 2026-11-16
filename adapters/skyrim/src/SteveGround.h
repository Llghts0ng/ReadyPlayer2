#pragma once

// Step 5e-3: what Steve stands on in Skyrim, as a Minecraft block kind, so Minecraft plays its own footsteps for it.
// See SteveGround.cpp.
namespace SteveGround
{
	// SkyCraft's DigMaterial numbers (mirrored in Minecraft's SkyrimGround.java). 0: nothing known.
	enum Material : std::uint32_t
	{
		kNone = 0, kGrass, kDirt, kStone, kCobble, kSnow, kIce, kSand, kGravel, kMud,
		kOakLog, kSpruceLog, kBirchLog, kPlanks, kMetal, kGlass, kOrganic, kCloth, kBone, kWeb, kAsh
	};

	// The ground under the player's feet (Skyrim's own footstep material, else the land texture there). Main thread.
	Material Under(RE::PlayerCharacter* a_player);
}
