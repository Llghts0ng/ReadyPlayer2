package readyplayer2.minecraft.client.bridge;

import com.google.gson.JsonObject;
import net.minecraft.client.Minecraft;

/**
 * Tells the hub "ready" once the player is in a world and can move (launcher step L2b; protocol/launcher-adapter.md,
 * section 4): a player and level exist, no screen is open (the "loading terrain" screen and menus are screens), and the
 * chunk under the player is loaded. Sent once per world joined; leaving the world resets it. The launcher's loading
 * screen ends on it, and its trip-time measurement stops on it.
 */
public final class ReadySignal {
	private static boolean sent;

	private ReadySignal() {}

	public static void endTick(Minecraft client) {
		if (client.player == null || client.level == null) {
			sent = false;
			return;
		}
		if (sent || client.gui.screen() != null || !client.level.isLoaded(client.player.blockPosition())) return;
		// With the Dragonborn as the traveller, not before Minecraft's player wears his body (owner, November 24).
		if (!readyplayer2.minecraft.client.dragonborn.DragonbornMode.bodyReady()) return;
		JsonObject ready = new JsonObject();
		ready.addProperty("type", "ready");
		// While the hub is not connected this keeps trying each tick, so a hub that connects later still hears it.
		if (BridgeClient.send(ready)) {
			sent = true;
			readyplayer2.minecraft.ReadyPlayer2.LOGGER.info("Bridge: ready (in the world, able to move)");
		}
	}
}
