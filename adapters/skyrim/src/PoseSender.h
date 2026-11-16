#pragma once

// Step 5d-3: Skyrim's pose sender (protocol/avatar-link.md sections 2 and 6). See PoseSender.cpp.
namespace PoseSender
{
	void Frame();          // once per frame: sends the player's skeleton pose while Minecraft wants it
	bool WantsFullRate();  // true while sending: the background frame cap would make his movement choppy
}
