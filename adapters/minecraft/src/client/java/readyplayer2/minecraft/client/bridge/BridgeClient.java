package readyplayer2.minecraft.client.bridge;

import com.google.gson.JsonArray;
import com.google.gson.JsonObject;
import com.google.gson.JsonParser;
import java.net.URI;
import java.net.http.HttpClient;
import java.net.http.WebSocket;
import java.time.Duration;
import java.util.concurrent.CompletionStage;
import java.util.concurrent.Executors;
import java.util.concurrent.ScheduledExecutorService;
import java.util.concurrent.TimeUnit;
import net.fabricmc.loader.api.FabricLoader;
import net.minecraft.ChatFormatting;
import net.minecraft.client.Minecraft;
import net.minecraft.network.chat.Component;
import readyplayer2.minecraft.ReadyPlayer2;

/**
 * Minecraft's end of the bridge (master design section 12, step 3; protocol/bridge.md): a WebSocket
 * to the local hub, using Java's built-in client. It connects when the game starts and tries again
 * every five seconds while the hub is not running, so the games and the hub can start in any order.
 *
 * The connection belongs to the client because the hub runs on the player's own PC, while the
 * Minecraft server may be elsewhere. Game actions asked for by the hub go through the player's
 * normal commands (for example "/rp2 background on"), so the server stays in charge.
 */
public final class BridgeClient {
	public static final String PROTOCOL = "0.2";
	private static final URI HUB = URI.create("ws://127.0.0.1:47682/bridge");
	private static final ScheduledExecutorService retry = Executors.newSingleThreadScheduledExecutor(r -> {
		Thread t = new Thread(r, "rp2-bridge");
		t.setDaemon(true);
		return t;
	});
	private static final HttpClient http = HttpClient.newBuilder().connectTimeout(Duration.ofSeconds(3)).build();

	private static volatile WebSocket socket;
	private static volatile boolean connected;
	private static boolean saidWaiting;
	private static final java.util.Set<String> peers = java.util.concurrent.ConcurrentHashMap.newKeySet();

	private BridgeClient() {}

	public static void start() {
		retry.execute(BridgeClient::connect);
	}

	public static boolean connected() {
		return connected;
	}

	/** One line for the player: is the hub there, and which other games are connected. */
	public static String status() {
		if (!connected) return "Not connected to the hub (start it with scripts\\start-hub.cmd).";
		if (peers.isEmpty()) return "Connected to the hub; no other games yet.";
		return "Connected to the hub; also connected: " + String.join(", ", peers.stream().map(BridgeClient::name).sorted().toList()) + ".";
	}
	/** Sends one message to the hub. Returns false if the hub is not connected. */
	public static boolean send(JsonObject message) {
		WebSocket ws = socket;
		if (!connected || ws == null) return false;
		synchronized (BridgeClient.class) {
			// Java's WebSocket allows one send at a time; wait for the previous one.
			ws.sendText(message.toString(), true).join();
		}
		return true;
	}

	/**
	 * The player walked into a portal leading to another game (master design section 12, step 4).
	 * Minecraft is in front now, so it first lets the hub bring the destination's window forward
	 * (Windows only allows that with the front program's permission).
	 */
	public static boolean portal(String destination) {
		if (!connected) return false;
		ForegroundPermission.allowAny();
		JsonObject m = new JsonObject();
		m.addProperty("type", "portal");
		m.addProperty("destination", destination);
		return send(m);
	}

	private static void connect() {
		http.newWebSocketBuilder().buildAsync(HUB, new Listener()).whenComplete((ws, error) -> {
			if (error != null) {
				if (!saidWaiting) {
					ReadyPlayer2.LOGGER.info("Bridge: hub not running at {}; trying again every 5 seconds", HUB);
					saidWaiting = true;
				}
				retry.schedule(BridgeClient::connect, 5, TimeUnit.SECONDS);
			}
		});
	}

	private static void lost(String why) {
		boolean was = connected;
		connected = false;
		socket = null;
		peers.clear();
		if (was) {
			ReadyPlayer2.LOGGER.info("Bridge: connection to the hub ended ({})", why);
			chat("Lost the connection to the hub.");
		}
		saidWaiting = false;
		retry.schedule(BridgeClient::connect, 5, TimeUnit.SECONDS);
	}

	private static final class Listener implements WebSocket.Listener {
		private final StringBuilder partial = new StringBuilder();
		private boolean ended;  // onError and onClose can both arrive; react once

		@Override
		public void onOpen(WebSocket ws) {
			socket = ws;
			connected = true;
			JsonObject hello = new JsonObject();
			hello.addProperty("type", "hello");
			hello.addProperty("game", "minecraft");
			hello.addProperty("adapter_version", FabricLoader.getInstance().getModContainer(ReadyPlayer2.MOD_ID)
					.map(m -> m.getMetadata().getVersion().getFriendlyString()).orElse("?"));
			hello.addProperty("protocol", PROTOCOL);
			hello.addProperty("pid", ProcessHandle.current().pid());  // lets the hub find this window for trips
			send(hello);
			ws.request(1);
		}

		@Override
		public CompletionStage<?> onText(WebSocket ws, CharSequence data, boolean last) {
			partial.append(data);
			if (last) {
				String text = partial.toString();
				partial.setLength(0);
				try {
					handle(JsonParser.parseString(text).getAsJsonObject());
				} catch (RuntimeException e) {
					ReadyPlayer2.LOGGER.warn("Bridge: could not read a message from the hub: {} ({})", text, e.toString());
				}
			}
			ws.request(1);
			return null;
		}

		@Override
		public CompletionStage<?> onClose(WebSocket ws, int statusCode, String reason) {
			if (!ended) lost("closed: " + statusCode + " " + reason);
			ended = true;
			return null;
		}

		@Override
		public void onError(WebSocket ws, Throwable error) {
			if (!ended) lost(error.toString());
			ended = true;
		}
	}

	private static void handle(JsonObject message) {
		String type = message.has("type") ? message.get("type").getAsString() : "";
		String from = message.has("from") ? message.get("from").getAsString() : "hub";
		switch (type) {
			case "welcome" -> {
				peers.clear();
				JsonArray list = message.getAsJsonArray("peers");
				if (list != null) list.forEach(p -> peers.add(p.getAsString()));
				ReadyPlayer2.LOGGER.info("Bridge: connected to hub {}", message.get("hub_version").getAsString());
				WorldShare.hubConnected();
				chat(status());
			}
			case "peer" -> {
				String game = message.get("game").getAsString();
				boolean on = message.get("connected").getAsBoolean();
				if (on) peers.add(game); else peers.remove(game);
				chat(name(game) + (on ? " connected." : " disconnected."));
			}
			case "notice" -> chat(name(from) + ": " + message.get("text").getAsString());
			case "travel_state" -> chat(name(from) + ": the character is " + ("away".equals(message.get("state").getAsString())
					? "away, safe in the holding cell." : "home."));
			case "trip" -> {
				// Minecraft's safe home is background mode (limbo dimension, no drawing, no sound).
				boolean arrive = "arrive".equals(message.get("leg").getAsString());
				String other = message.has("other") ? name(message.get("other").getAsString()) : "another world";
				// Launcher L2c: who travels. Set before background mode goes off, so the Dragonborn's body is on first.
				if (message.has("character") && !message.get("character").isJsonNull())
					readyplayer2.minecraft.client.dragonborn.DragonbornMode.setTraveller(message.get("character").getAsString());
				runCommand("rp2 background " + (arrive ? "off" : "on"));
				if (arrive) TripFocus.arrived();  // take the mouse once the window is in front (launcher L2c fix)
				chat(arrive ? "Arriving from " + other + "." : "Leaving for " + other + ".");
			}
			// Launcher L2c follow-up: who travels, sent when Minecraft connects and when the character changes.
			case "traveller" -> readyplayer2.minecraft.client.dragonborn.DragonbornMode.setTraveller(
					message.has("character") && !message.get("character").isJsonNull() ? message.get("character").getAsString() : "");
			// Launcher L3c: share this world with the session while the launcher hosts (WorldShare).
			case "share" -> WorldShare.want(message.has("port") && !message.get("port").isJsonNull() ? message.get("port").getAsInt() : 0);
			// Launcher L4b-3: leave this world and join the session host's (a joiner follows the host).
			case "join" -> {
				if (message.has("address") && !message.get("address").isJsonNull()) WorldJoin.join(message.get("address").getAsString());
			}
			// Launcher L4b-2: open (or first make) a world the launcher names, for example the Dragonborn's own world.
			case "start" -> {
				if (message.has("world") && !message.get("world").isJsonNull())
					WorldStart.want(message.get("world").getAsString(), message.has("name") && !message.get("name").isJsonNull() ? message.get("name").getAsString() : null);
			}
			case "background" -> runCommand("rp2 background " + (message.get("on").getAsBoolean() ? "on" : "off"));
			case "travel" -> chat(name(from) + " asked Minecraft to travel; Minecraft has no safe home yet (background mode stands in: /rp2 background on).");
			case "error" -> chat("Hub: " + message.get("text").getAsString());
			default -> ReadyPlayer2.LOGGER.info("Bridge: ignored message of type '{}': {}", type, message);
		}
	}

	/** Runs a command as the player, on the game thread, as if typed. */
	private static void runCommand(String command) {
		Minecraft client = Minecraft.getInstance();
		client.execute(() -> {
			if (client.getConnection() == null) {
				ReadyPlayer2.LOGGER.info("Bridge: not in a world, so '/{}' was not run", command);
				return;
			}
			ReadyPlayer2.LOGGER.info("Bridge: running '/{}' for the hub", command);
			client.getConnection().sendCommand(command);
		});
	}

	/** Shows a line in chat (when in a world) and always writes it to the log. */
	public static void chat(String text) {
		ReadyPlayer2.LOGGER.info("Bridge: {}", text);
		Minecraft client = Minecraft.getInstance();
		client.execute(() -> {
			if (client.player == null) return;
			client.player.sendSystemMessage(Component.literal("[Bridge] ").withStyle(ChatFormatting.AQUA)
					.append(Component.literal(text).withStyle(ChatFormatting.WHITE)));
		});
	}

	private static String name(String game) {
		return switch (game) {
			case "skyrim" -> "Skyrim";
			case "minecraft" -> "Minecraft";
			case "hub" -> "Hub";
			default -> game;
		};
	}
}
