package readyplayer2.minecraft.client.bridge;

import com.google.gson.JsonObject;
import net.fabricmc.loader.api.FabricLoader;
import net.minecraft.client.Minecraft;
import net.minecraft.client.server.IntegratedServer;
import net.minecraft.server.MinecraftServer.MultiplayerScope;
import readyplayer2.minecraft.ReadyPlayer2;

/**
 * Launcher step L3c (launcher plan; protocol/session.md; option B1 "Open to LAN", DECIDED by the owner, November 24, 2026):
 * while the player's launcher hosts a session, the world the player is in is opened to the network on a fixed port, the
 * same as Minecraft's own "Open to LAN", so friends' launchers can start Minecraft straight into it
 * ({@code --quickPlayMultiplayer <address>}). The launcher says so with the bridge message {"type":"share","port":N}
 * (port 0 or null: not hosting). This end answers {"type":"shared","port":N,"open":true|false} whenever that changes, and
 * the host's launcher tells joiners whether the Minecraft world is open.
 *
 * Friends get no command rights (Minecraft's guest default); our own /rp2 commands need none. The test client has no real
 * Minecraft account, so in the development setup the shared world does not check accounts (offline mode); a normal game
 * keeps Minecraft's account check (L4, real players through Prism Launcher).
 */
public final class WorldShare {
	private static volatile int wantedPort;
	private static IntegratedServer triedOn;  // one attempt per world opened, so a taken port is not retried every tick
	private static boolean weOpened;
	private static Boolean reported;  // last "open" sent to the hub; null: send again (new hub connection)
	private static int reportedPort;

	private WorldShare() {}

	/** From the bridge: the session's port for Minecraft, or 0 when this launcher does not host. */
	public static void want(int port) {
		wantedPort = Math.max(0, port);
		ReadyPlayer2.LOGGER.info("Bridge: {}", port > 0 ? "the launcher hosts a session; this world is shared on port " + port
				: "the launcher does not host; this world is not shared");
	}

	/** The hub connection was made again: say the state once more. */
	public static void hubConnected() {
		Minecraft.getInstance().execute(() -> reported = null);
	}

	public static void endTick(Minecraft client) {
		IntegratedServer server = client.getSingleplayerServer();
		int port = wantedPort;
		if (server == null) {
			triedOn = null;
			weOpened = false;
		} else if (port > 0 && !server.isPublished() && triedOn != server && client.player != null && client.getConnection() != null) {
			triedOn = server;
			if (FabricLoader.getInstance().isDevelopmentEnvironment()) server.setUsesAuthentication(false);
			weOpened = server.publishServer(MultiplayerScope.LAN, false, port);
			if (weOpened) BridgeClient.chat("This world is open to your session's players (port " + port + ").");
			else BridgeClient.chat("Could not open this world to your session: port " + port + " is taken by another program.");
		} else if (port == 0 && weOpened && server.isPublished()) {
			server.unpublishServer();
			weOpened = false;
			triedOn = null;
			BridgeClient.chat("Your launcher stopped hosting; this world is closed to other players.");
		}
		boolean open = server != null && server.isPublished();
		int openPort = open ? server.getPort() : port;
		if (reported != null && reported == open && reportedPort == openPort) return;
		JsonObject m = new JsonObject();
		m.addProperty("type", "shared");
		m.addProperty("port", openPort);
		m.addProperty("open", open);
		if (BridgeClient.send(m)) {
			reported = open;
			reportedPort = openPort;
		}
	}
}
