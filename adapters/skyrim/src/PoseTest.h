#pragma once

// Pose-streaming go/no-go test (master design 4.4 item 1a; section 12, step 5a). See PoseTest.cpp.
namespace PoseTest
{
	void Install();  // after game data loads

	// True while the test runs: the background frame cap is lifted, because a home game that streams
	// a pose must update at the visited world's full rate (4.4 item 1a, risk 3).
	bool WantsFullRate();
}
