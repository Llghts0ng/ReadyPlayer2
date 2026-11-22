#pragma once

// Step 5d-7b2: the Dragonborn visiting Minecraft is played from Minecraft's window. See DragonbornControls.cpp.
namespace DragonbornControls
{
	void Install();                                // after game data loads
	void SetVisiting(bool a_visiting);             // McBlockCollision: he is on Minecraft's terrain (or no longer)
	bool Visiting();                               // he is on Minecraft's terrain now
	void SetFront(bool a_front);                   // Skyrim is (or is not) the front window
	void SkyrimKeys(std::uint32_t (&a_out)[16]);   // the keys (SDL bits) Skyrim's controls take from Minecraft
	bool MenuOpen();                               // a Skyrim menu that takes the cursor or pauses the game is open
	bool KeyHeld(std::uint32_t a_dik);             // Minecraft holds this key (DirectInput code) down for Skyrim now
	bool ActivateHeld();                           // 6d-2 polish: a button Skyrim maps to Activate (E) is held for him now
}
