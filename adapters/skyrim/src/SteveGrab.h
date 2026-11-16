#pragma once

// Objects grabbed while Steve is shown stay in front of Steve's eyes (owner's bug, November 15, 2026). See SteveGrab.cpp.
namespace SteveGrab
{
	// Called after Skyrim's player update and after the camera is placed, so this frame's aim wins over Skyrim's own.
	void Update(bool a_afterCamera);
}
