package readyplayer2.minecraft.client.bridge;

import net.minecraft.client.Minecraft;
import readyplayer2.minecraft.client.avatar.SkyrimControls;

/**
 * After a trip arrives in Minecraft, takes the mouse as soon as Minecraft's window is in front (launcher L2c fix). While
 * Steve was in Skyrim our mod kept Minecraft from grabbing the mouse (InputConstantsMixin), so on coming back the camera
 * did not follow the mouse until the player clicked the window once (owner, November 24, 2026). Gives up after 10 seconds,
 * so a later Alt-Tab never grabs the mouse unasked.
 */
public final class TripFocus {
	private static final long GIVE_UP_MS = 10_000;
	private static volatile long arrivedAt;

	private TripFocus() {}

	/** A trip just arrived in Minecraft (any thread). */
	public static void arrived() {
		arrivedAt = System.currentTimeMillis();
	}

	public static void endTick(Minecraft client) {
		long since = arrivedAt;
		if (since == 0) return;
		if (System.currentTimeMillis() - since > GIVE_UP_MS) {
			arrivedAt = 0;
			return;
		}
		if (client.player == null || !client.isWindowActive() || client.gui.screen() != null || SkyrimControls.active()) return;
		if (!client.mouseHandler.isMouseGrabbed()) {
			client.mouseHandler.grabMouse();
			readyplayer2.minecraft.ReadyPlayer2.LOGGER.info("Bridge: trip arrived; took the mouse for the camera");
		}
		arrivedAt = 0;
	}
}
