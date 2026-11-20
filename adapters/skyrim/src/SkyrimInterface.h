#pragma once

struct IDXGISwapChain;

// Step 6c-1: the Dragonborn's Skyrim interface over Minecraft (docs/research/skyrim-interface-in-minecraft.md).
namespace SkyrimInterface
{
	// In Present, before Skyrim's own Present: catches the interface on first use, ships the newest finished picture to
	// Minecraft and clears ours for the next frame. Does nothing unless the Dragonborn is visiting Minecraft.
	void Frame(IDXGISwapChain* a_swapChain);
}
