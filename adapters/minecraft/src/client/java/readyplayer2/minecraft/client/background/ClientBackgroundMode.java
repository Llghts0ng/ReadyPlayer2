package readyplayer2.minecraft.client.background;

import net.minecraft.client.InactivityFpsLimit;
import net.minecraft.client.Minecraft;
import net.minecraft.client.Options;
import net.minecraft.client.gui.screens.PauseScreen;
import readyplayer2.minecraft.ReadyPlayer2;

/**
 * Client half of background mode (master design 4.11): turn off what the character does not need
 * instead of hiding it. While active, world rendering is skipped and every sound request is blocked
 * before anything is loaded or decoded (see the mixins), the frame rate is capped, and the game keeps
 * running when unfocused. The menu layer still draws, for inventory overlays later.
 */
public final class ClientBackgroundMode {
	private static volatile boolean active;
	private static int savedFramerate;
	private static boolean savedPauseOnLostFocus;
	private static InactivityFpsLimit savedInactivity;

	private ClientBackgroundMode() {}

	public static boolean active() {
		return active;
	}

	public static void set(Minecraft client, boolean on) {
		// A pause menu opened while the window was losing focus (during a trip) would pause a
		// single-player world, and would greet the player on arrival; close it either way.
		if (client.gui.screen() instanceof PauseScreen) client.gui.setScreen(null);
		if (on == active) return;
		Options options = client.options;
		if (on) {
			savedFramerate = options.framerateLimit().get();
			savedPauseOnLostFocus = options.pauseOnLostFocus;
			savedInactivity = options.inactivityFpsLimit().get();
			options.framerateLimit().set(10);
			options.pauseOnLostFocus = false;
			options.inactivityFpsLimit().set(InactivityFpsLimit.MINIMIZED);
			client.getSoundManager().stop();
			active = true;
		} else {
			active = false;
			options.framerateLimit().set(savedFramerate);
			options.pauseOnLostFocus = savedPauseOnLostFocus;
			options.inactivityFpsLimit().set(savedInactivity);
		}
		ReadyPlayer2.LOGGER.info("Client background mode {}", on ? "on: no world rendering, no audio, 10 fps cap" : "off");
	}
}
