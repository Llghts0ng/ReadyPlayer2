package readyplayer2.minecraft;

import com.google.gson.JsonObject;
import com.mojang.brigadier.arguments.IntegerArgumentType;
import java.util.Optional;
import net.fabricmc.api.ModInitializer;
import net.fabricmc.fabric.api.networking.v1.ServerPlayConnectionEvents;
import net.fabricmc.fabric.api.command.v2.CommandRegistrationCallback;
import net.fabricmc.fabric.api.event.lifecycle.v1.ServerTickEvents;
import net.fabricmc.fabric.api.networking.v1.PayloadTypeRegistry;
import net.fabricmc.fabric.api.networking.v1.ServerPlayNetworking;
import net.minecraft.commands.Commands;
import net.minecraft.network.chat.Component;
import net.minecraft.resources.Identifier;
import net.minecraft.server.level.ServerPlayer;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import readyplayer2.minecraft.ability.AbilityDefinition;
import readyplayer2.minecraft.ability.AbilityExecutor;
import readyplayer2.minecraft.background.BackgroundMode;
import readyplayer2.minecraft.background.BackgroundPayload;
import readyplayer2.minecraft.background.VisitPlacePayload;
import readyplayer2.minecraft.network.ShoutPayload;
import readyplayer2.minecraft.sampling.SampleCache;
import readyplayer2.minecraft.sampling.SkyrimShoutTranslator;

/**
 * Entry point for the parts of the mod that run on the server (and in single player, on the
 * built-in server). The server decides what a shout hits, so every player sees the same result.
 *
 * Owning the games is a requirement (master design principle 16): the Dragonborn's shout comes only
 * from the player's sampled Skyrim data. Without it the shout is unavailable and the player is told
 * how to fix that; there is no placeholder fallback.
 */
public class ReadyPlayer2 implements ModInitializer {
	public static final String MOD_ID = "readyplayer2";
	public static final Logger LOGGER = LoggerFactory.getLogger(MOD_ID);
	private static final String MISSING_DATA =
			"No sampled Skyrim data found. Run the importer (importer/run-importer.cmd) on a PC that owns Skyrim, then restart.";

	/** Empty when the sampled Skyrim data is missing. */
	private static Optional<AbilityExecutor> shout = Optional.empty();

	@Override
	public void onInitialize() {
		shout = loadDragonbornShout().map(AbilityExecutor::new);

		// The client sends this message when the shout key goes down and comes up.
		PayloadTypeRegistry.serverboundPlay().register(ShoutPayload.TYPE, ShoutPayload.CODEC);
		PayloadTypeRegistry.clientboundPlay().register(BackgroundPayload.TYPE, BackgroundPayload.CODEC);
		PayloadTypeRegistry.serverboundPlay().register(VisitPlacePayload.TYPE, VisitPlacePayload.CODEC);
		ServerPlayNetworking.registerGlobalReceiver(VisitPlacePayload.TYPE, (payload, context) -> BackgroundMode.placeWhileAway(context.player(), payload));
		// Step 5d-7: a player's own client says they are (or no longer are) the visiting Dragonborn, moved by Skyrim.
		PayloadTypeRegistry.serverboundPlay().register(readyplayer2.minecraft.network.DragonbornVisitPayload.TYPE, readyplayer2.minecraft.network.DragonbornVisitPayload.CODEC);
		ServerPlayNetworking.registerGlobalReceiver(readyplayer2.minecraft.network.DragonbornVisitPayload.TYPE,
			(payload, context) -> readyplayer2.minecraft.visit.DragonbornGuest.set(context.player().getUUID(), payload.visiting()));
		ServerPlayConnectionEvents.DISCONNECT.register((handler, server) -> readyplayer2.minecraft.visit.DragonbornGuest.set(handler.getPlayer().getUUID(), false));
		ServerPlayNetworking.registerGlobalReceiver(ShoutPayload.TYPE, (payload, context) -> {
			if (!payload.pressed()) {
				shout.ifPresent(s -> s.release(context.player()));
			} else if (withShout(context.player())) {
				shout.get().startCharging(context.player());
			}
		});
		ServerTickEvents.END_SERVER_TICK.register(server -> shout.ifPresent(s -> s.tick(server)));
		ServerTickEvents.END_SERVER_TICK.register(BackgroundMode::tick);
		readyplayer2.minecraft.combat.SkyrimCombat.init();  // step 5e-2: Minecraft's combat for Steve in Skyrim
		readyplayer2.minecraft.combat.DragonbornCombat.init();  // step 6d-2: the visiting Dragonborn's hits on our mobs
		ServerPlayConnectionEvents.JOIN.register((handler, sender, server) -> BackgroundMode.rescueIfStranded(handler.getPlayer()));

		// "/rp2 shout [words]" shouts that many words as if the key were held; "/rp2 cooldown" clears your cooldown.
		CommandRegistrationCallback.EVENT.register((dispatcher, buildContext, selection) ->
				dispatcher.register(Commands.literal("rp2")
						.then(Commands.literal("shout")
								.executes(ctx -> {
									ServerPlayer player = ctx.getSource().getPlayerOrException();
									if (withShout(player)) shout.get().shoutWords(player, shout.get().ability().words().size());
									return 1;
								})
								.then(Commands.argument("words", IntegerArgumentType.integer(1, 3)).executes(ctx -> {
									ServerPlayer player = ctx.getSource().getPlayerOrException();
									if (withShout(player)) shout.get().shoutWords(player, IntegerArgumentType.getInteger(ctx, "words"));
									return 1;
								})))
						.then(Commands.literal("cooldown").executes(ctx -> {
							ServerPlayer player = ctx.getSource().getPlayerOrException();
							if (withShout(player)) shout.get().resetCooldown(player);
							return 1;
						}))
						// "/rp2 background on|off": Phase 1b test of running Minecraft behind another game.
						.then(Commands.literal("background")
								.then(Commands.literal("on").executes(ctx -> {
									try {
										BackgroundMode.enter(ctx.getSource().getPlayerOrException());
									} catch (RuntimeException e) {
										LOGGER.error("/rp2 background on failed", e);  // Minecraft itself only says "an unexpected error"
										throw e;
									}
									return 1;
								}))
								.then(Commands.literal("off").executes(ctx -> {
									BackgroundMode.leave(ctx.getSource().getPlayerOrException());
									return 1;
								})))));
	}

	/** True if the shout is available; otherwise tells the player why not. */
	private static boolean withShout(ServerPlayer player) {
		if (shout.isPresent()) return true;
		player.sendOverlayMessage(Component.literal(MISSING_DATA));
		return false;
	}

	/** The Dragonborn's shout, translated from the player's sampled Skyrim data. */
	private static Optional<AbilityDefinition> loadDragonbornShout() {
		JsonObject dragonborn = SampleCache.bundled("avatars/dragonborn");
		// The voice of the player's own Skyrim character, read from their save by the importer.
		// The avatar file's voice_type is used only when no save was found.
		String voiceType = SampleCache.read("skyrim/character")
				.filter(c -> c.has("voice_type") && !c.get("voice_type").isJsonNull())
				.map(c -> {
					LOGGER.info("Character from Skyrim save: {} ({} {})", c.get("name").getAsString(),
							c.get("sex").getAsString(), c.get("race").getAsString());
					return c.get("voice_type").getAsString();
				})
				.orElseGet(() -> dragonborn.has("voice_type") ? dragonborn.get("voice_type").getAsString() : "MaleEvenToned");
		String sampled = dragonborn.getAsJsonObject("shout").get("sampled").getAsString();
		var sampledShout = SampleCache.read(sampled);
		if (sampledShout.isEmpty()) {
			LOGGER.error("{} (looked for {}/{}.json)", MISSING_DATA, SampleCache.root(), sampled);
			return Optional.empty();
		}
		var settings = SampleCache.read("skyrim/shout_settings").orElseGet(JsonObject::new);
		AbilityDefinition ability = new SkyrimShoutTranslator(SampleCache.bundled("translation/skyrim"), settings)
				.translate(sampledShout.get(), voiceType);
		LOGGER.info("Loaded sampled shout '{}' from {} with {} word(s); voice {}: {}", ability.displayName(), SampleCache.root(),
				ability.words().size(), voiceType, ability.voice());
		for (AbilityDefinition.Word w : ability.words()) {
			LOGGER.info("  {}: charge {}s, cooldown {}s, range {} m, cone {} degrees, sounds {}",
					w.name(), w.chargeSeconds(), w.cooldownSeconds(), String.format("%.1f", w.target().rangeMeters()),
					w.target().angleDegrees(), w.sounds());
			for (AbilityDefinition.Effect e : w.effects()) LOGGER.info("    {}", e);
		}
		return Optional.of(ability);
	}

	public static Identifier id(String path) {
		return Identifier.fromNamespaceAndPath(MOD_ID, path);
	}
}
