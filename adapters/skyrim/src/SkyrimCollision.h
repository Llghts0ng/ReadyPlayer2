#pragma once

#include "McSpace.h"

// Step 5e-4: Skyrim's collision around Steve, sent to Minecraft as exact triangles so Minecraft's own movement code
// walks him over Skyrim's ground and stops him at its walls. See SkyrimCollision.cpp.
namespace SkyrimCollision
{
	constexpr int kRegionSize = 8;  // blocks per region edge; must match Minecraft's SkyrimCollision.REGION_SIZE

	void Start();                           // after game data loads: starts the worker thread
	void Reset(std::uint32_t a_epoch);      // a new world: Minecraft drops everything it has from older epochs
	void Update(const McSpace::Vec& a_mc);  // main thread, once a frame: sends the regions around Steve (Minecraft coords)
}
