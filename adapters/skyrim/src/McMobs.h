#pragma once

#include "AvatarLink.h"

// Step 6d-1: invisible Skyrim stand-ins for the Minecraft mobs near the visiting Dragonborn. See McMobs.cpp.
// Step 6d-3: Minecraft's hits on him land through Skyrim's own hit code; his death is Minecraft's (master design 4.12 item 10).
namespace McMobs
{
	void Install();                              // step 6d-2: listen for Skyrim's hit events on stand-ins
	void Update(RE::PlayerCharacter* a_player);  // each frame while he is on Minecraft's terrain (McBlockCollision)
	void Clear();                                // the stand-ins are put aside (the visit ends, or he respawns elsewhere)
	void EndVisit(RE::PlayerCharacter* a_player);  // step 6d-3: the visit ends: Skyrim's own death rules again, health back if he was dead
	// Step 6d-3. Any thread: Minecraft's events about him (kEvDragonHurt, kEvDragonRespawned), handled in the next Update.
	void QueueEvent(const AvatarLink::McEvent& a_event);
	bool Dead();  // his health ran out: Minecraft's death and respawn run, and its player must not follow him
	// Minecraft's player lives again after his death, at these feet (Minecraft coordinates): true once per respawn.
	bool TakeRespawn(double& a_x, double& a_y, double& a_z);
}
