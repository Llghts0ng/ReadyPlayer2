package readyplayer2.minecraft.client.background;

import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.screens.PauseScreen;
import readyplayer2.minecraft.ReadyPlayer2;

/**
 * Client half of background mode (master design 4.11): turn off what the character does not need
 * instead of hiding it. While active, world rendering is skipped and every sound request is blocked
 * before anything is loaded or decoded (see the mixins), the frame rate is capped at 10 (FramerateLimitMixin),
 * and the game keeps running when unfocused (PauseWhileAwayMixin). The menu layer still draws.
 *
 * The player's own settings are never changed (owner's test, November 15, 2026: Minecraft closed during a trip saved
 * the background values, and the next start ran at 9 frames a second).
 */
public final class ClientBackgroundMode {
	private static volatile boolean active;

	private ClientBackgroundMode() {}

	public static boolean active() {
		return active;
	}

	public static void set(Minecraft client, boolean on) {
		// A pause menu opened while the window was losing focus (during a trip) would pause a
		// single-player world, and would greet the player on arrival; close it either way.
		if (client.gui.screen() instanceof PauseScreen) client.gui.setScreen(null);
		if (on == active) return;
		if (on) client.getSoundManager().stop();
		active = on;
		ReadyPlayer2.LOGGER.info("Client background mode {}", on ? "on: no world rendering, no audio, 10 fps cap" : "off");
	}
}
