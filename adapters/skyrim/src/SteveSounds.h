#pragma once

// Step 5e-3, sounds: while Steve is shown, the Dragonborn's own body makes no sound. See SteveSounds.cpp.
namespace SteveSounds
{
	void Install();  // after game data loads
	void Update();   // every frame (StevePuppet's player update)
}
