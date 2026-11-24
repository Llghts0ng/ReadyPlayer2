#pragma once

// Prototype 3: living alongside Skyrim Together Reborn (third_party/skyrim-together.md). See StrCompat.cpp.
namespace StrCompat
{
	void Install();      // after game data loads; does nothing when Skyrim Together is not running
	bool Running();      // Skyrim was started by Skyrim Together's launcher
	HWND RealForeground();  // the real front window (our own focus watch must not see the answer given to Skyrim Together)
}
