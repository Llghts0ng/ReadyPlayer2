#pragma once

// Step 5e-1, being Steve in Skyrim: input to Minecraft and Skyrim's HUD giving way to Minecraft's. See SteveControls.cpp.
namespace SteveControls
{
	void Install();                          // after game data loads
	void Frame();                            // once a frame (Present): takes this frame's snapshots, hides or restores HUD parts
	void SetFront(bool a_front);             // Skyrim is (or is not) the front window
	void SetViewport(int a_width, int a_height);
	bool Active();                           // input is being shared with Minecraft this frame
	bool ScreenOpen();                       // a Minecraft screen (inventory, chat, menu) is open
	void Cursor(int& a_x, int& a_y);         // the pointer drawn over Minecraft's screens, in Skyrim's pixels
	bool ForSkyrim(const RE::InputEvent* a_event);  // false when this event is Minecraft's (test keys check this)
}
