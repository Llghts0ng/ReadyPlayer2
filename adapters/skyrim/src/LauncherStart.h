#pragma once

// The launcher's start straight into the world (launcher step L2b; protocol/launcher-adapter.md). See LauncherStart.cpp.
namespace LauncherStart
{
	void Install();                       // after game data loads
	void LoadWhenReady(std::string save);  // from the bridge's "start" message; any thread
	void OnGameLoaded();                  // a game was loaded or a new one started: watch for "ready"
}
