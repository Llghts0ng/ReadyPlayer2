#pragma once

// Skyrim's end of the avatar link (step 5b; master design 4.4 item 1a). See AvatarLink.cpp.
namespace AvatarLink
{
	void Start();  // after game data loads: creates the shared memory Minecraft opens
	void Frame();  // once per frame: heartbeat, then read everything Minecraft sent
}
