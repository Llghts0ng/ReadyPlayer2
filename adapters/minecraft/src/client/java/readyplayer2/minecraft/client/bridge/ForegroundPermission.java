package readyplayer2.minecraft.client.bridge;

import com.sun.jna.Library;
import com.sun.jna.Native;
import readyplayer2.minecraft.ReadyPlayer2;

/**
 * Lets the hub bring another game's window to the front during a trip (master design section 12,
 * step 4a). Windows only lets a program take the front if the program in front allows it, so
 * Minecraft calls AllowSetForegroundWindow just before it reports a portal. Uses JNA, which
 * Minecraft already ships. Does nothing on other systems.
 */
final class ForegroundPermission {
	private static final int ANY_PROCESS = -1;  // ASFW_ANY

	private interface User32 extends Library {
		boolean AllowSetForegroundWindow(int processId);
	}

	private static User32 user32;
	private static boolean unavailable;

	private ForegroundPermission() {}

	static synchronized void allowAny() {
		if (unavailable) return;
		try {
			if (user32 == null) user32 = Native.load("user32", User32.class);
			if (!user32.AllowSetForegroundWindow(ANY_PROCESS)) ReadyPlayer2.LOGGER.info("Bridge: Windows did not grant foreground permission (Minecraft may not be in front)");
		} catch (Throwable e) {
			unavailable = true;
			ReadyPlayer2.LOGGER.info("Bridge: cannot grant foreground permission on this system ({})", e.toString());
		}
	}
}
