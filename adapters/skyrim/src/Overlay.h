#pragma once

// Step 5e-1: Minecraft's HUD and menus drawn over Skyrim's frame. See Overlay.cpp.
namespace Overlay
{
	void Draw(void* a_swapChain);  // in Present, before the frame is shown
}
