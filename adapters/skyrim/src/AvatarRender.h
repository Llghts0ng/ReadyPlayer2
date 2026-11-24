#pragma once

// Draws Steve, as Minecraft posed him, in place of the player's body (step 5b-2). See AvatarRender.cpp.
namespace AvatarRender
{
	void Install();  // after game data loads
	bool SteveShown();  // the Y key has Steve shown in place of the player's body
	void SetSteveShown(bool a_shown);  // launcher L2c: a trip with Steve shows him (as Y does); main thread
}
