#pragma once

// Skyrim's end of the bridge to the local hub (master design section 12, step 3; protocol/bridge.md).
// See Bridge.cpp.
namespace Bridge
{
	void Start();  // after game data loads
	void ReportTravelState(bool away);  // tells the other games; safe to call from any thread
	void ReportReady();  // launcher L2b: the player is in the world and can move; any thread
	void ReportVisitorSaved(const std::string& save);  // launcher L4b-4: Steve's visitor character is saved; any thread
	void Portal(const std::string& destination);  // the player walked into a portal (main thread)
}
