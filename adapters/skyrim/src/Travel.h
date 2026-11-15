#pragma once

// Safe home (master design section 12, step 2; 4.11). See Travel.cpp.
namespace Travel
{
	void Install();  // after game data loads
	void RegisterSaveData();  // at plugin load
}
