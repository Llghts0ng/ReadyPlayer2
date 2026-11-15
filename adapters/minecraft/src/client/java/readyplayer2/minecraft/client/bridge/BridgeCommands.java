package readyplayer2.minecraft.client.bridge;

import com.google.gson.JsonObject;
import com.mojang.brigadier.arguments.StringArgumentType;
import net.fabricmc.fabric.api.client.command.v2.ClientCommandRegistrationCallback;
import net.fabricmc.fabric.api.client.command.v2.ClientCommands;
import net.fabricmc.fabric.api.client.networking.v1.ClientPlayConnectionEvents;

/**
 * TEMPORARY TEST COMMANDS for the bridge (master design section 12, step 3), typed in Minecraft chat:
 *   /bridge                       is the hub connected, and which games
 *   /bridge say <text>            show a message in every other connected game
 *   /bridge travel away|back      send the Skyrim character to the safe home, or back
 *   /bridge portal skyrim         a trip to Skyrim, as if walking into a portal (step 4a)
 * Real portals (step 4b) replace the travel and portal commands.
 */
public final class BridgeCommands {
	private BridgeCommands() {}

	public static void register() {
		ClientPlayConnectionEvents.JOIN.register((handler, sender, client) -> BridgeClient.chat(BridgeClient.status()));

		ClientCommandRegistrationCallback.EVENT.register((dispatcher, buildContext) -> dispatcher.register(
				ClientCommands.literal("bridge")
						.executes(ctx -> {
							BridgeClient.chat(BridgeClient.status());
							return 1;
						})
						.then(ClientCommands.literal("say")
								.then(ClientCommands.argument("text", StringArgumentType.greedyString()).executes(ctx -> {
									JsonObject m = message("notice", "all");
									m.addProperty("text", StringArgumentType.getString(ctx, "text"));
									send(m, "Sent.");
									return 1;
								})))
						.then(ClientCommands.literal("portal")
								.then(ClientCommands.literal("skyrim").executes(ctx -> {
									if (!BridgeClient.portal("skyrim")) BridgeClient.chat(BridgeClient.status());
									return 1;
								})))
						.then(ClientCommands.literal("travel")
								.then(ClientCommands.literal("away").executes(ctx -> travel("away")))
								.then(ClientCommands.literal("back").executes(ctx -> travel("back"))))));
	}

	private static int travel(String direction) {
		JsonObject m = message("travel", "skyrim");
		m.addProperty("direction", direction);
		send(m, "Asked Skyrim to send the character " + direction + ".");
		return 1;
	}

	private static JsonObject message(String type, String to) {
		JsonObject m = new JsonObject();
		m.addProperty("type", type);
		m.addProperty("to", to);
		return m;
	}

	private static void send(JsonObject message, String done) {
		BridgeClient.chat(BridgeClient.send(message) ? done : BridgeClient.status());
	}
}
