#pragma once

// Steve's third-person camera at Minecraft's distance (step 5e-1 follow-up). See SteveCamera.cpp.
namespace SteveCamera
{
	void Install();  // after game data loads, after AvatarRender::Install (which sets up the trampoline)
}
