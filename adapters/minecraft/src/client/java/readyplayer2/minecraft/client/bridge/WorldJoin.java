package readyplayer2.minecraft.client.bridge;

import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.screens.ConnectScreen;
import net.minecraft.client.gui.screens.TitleScreen;
import net.minecraft.client.gui.screens.multiplayer.JoinMultiplayerScreen;
import net.minecraft.client.multiplayer.ClientLevel;
import net.minecraft.client.multiplayer.ServerData;
import net.minecraft.client.multiplayer.resolver.ServerAddress;
import readyplayer2.minecraft.ReadyPlayer2;

/**
 * Launcher L4b-3: leaves the world Minecraft is in and joins the session host's (bridge message
 * {"type":"join","address":"ip:port"}), so a joiner's Minecraft follows the host without being closed (sessions follow
 * the host, DECIDED, owner, November 25, 2026). Leaving is what the pause menu's "Save and Quit" does
 * (Minecraft.disconnectFromWorld: a single-player world is saved first); joining is what quick-play multiplayer does
 * (ConnectScreen.startConnecting). The server is not added to the player's server list.
 */
public final class WorldJoin {
	private WorldJoin() {}

	public static void join(String address) {
		if (address == null || address.isBlank()) return;
		Minecraft client = Minecraft.getInstance();
		client.execute(() -> {
			ReadyPlayer2.LOGGER.info("Bridge: joining the session's world at {}{}", address,
					client.level != null ? " (leaving this world first)" : "");
			if (client.level != null) client.disconnectFromWorld(ClientLevel.DEFAULT_QUIT_MESSAGE);
			ServerData server = new ServerData("Ready Player-2 session", address, ServerData.Type.OTHER);
			ConnectScreen.startConnecting(new JoinMultiplayerScreen(new TitleScreen()), client,
					ServerAddress.parseString(address), server, false, null);
		});
	}
}
