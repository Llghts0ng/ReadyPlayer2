#pragma once

// TEMPORARY experiment: why Minecraft-mob stand-ins crash when they move. See StandInTest.cpp.
namespace StandInTest
{
	void Install();          // after game data loads
	void MainThreadFrame();  // each frame on the main thread (McBlockCollision's main-loop hook)
}
