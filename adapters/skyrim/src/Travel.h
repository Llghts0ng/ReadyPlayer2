#pragma once

// Safe home (master design section 12, step 2; 4.11). See Travel.cpp.
namespace Travel
{
	void Install();  // after game data loads
	void RegisterSaveData();  // at plugin load

	// Main thread only. Used by the H test key and by the bridge (Bridge.cpp).
	bool IsAway();
	void Depart();  // to the holding cell
	void Return();  // back to the exact spot
}
