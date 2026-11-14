package readyplayer2.minecraft;

import com.google.gson.JsonObject;
import com.mojang.brigadier.arguments.IntegerArgumentType;
import net.fabricmc.api.ModInitializer;
import net.fabricmc.fabric.api.command.v2.CommandRegistrationCallback;
import net.fabricmc.fabric.api.event.lifecycle.v1.ServerTickEvents;
import net.fabricmc.fabric.api.networking.v1.PayloadTypeRegistry;
import net.fabricmc.fabric.api.networking.v1.ServerPlayNetworking;
import net.minecraft.commands.Commands;
import net.minecraft.resources.Identifier;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import readyplayer2.minecraft.ability.AbilityDefinition;
import readyplayer2.minecraft.ability.AbilityExecutor;
import readyplayer2.minecraft.network.ShoutPayload;
import readyplayer2.minecraft.sampling.SampleCache;
import readyplayer2.minecraft.sampling.SkyrimShoutTranslator;

/**
 * Entry point for the parts of the mod that run on the server (and in single player, on the
 * built-in server). The server decides what a shout hits, so every player sees the same result.
 */
public class ReadyPlayer2 implements ModInitializer {
	public static final String MOD_ID = "readyplayer2";
	public static final Logger LOGGER = LoggerFactory.getLogger(MOD_ID);

	private static AbilityExecutor shout;

	@Override
	public void onInitialize() {
		shout = new AbilityExecutor(loadDragonbornShout());

		// The client sends this message when the shout key goes down and comes up.
		PayloadTypeRegistry.serverboundPlay().register(ShoutPayload.TYPE, ShoutPayload.CODEC);
		ServerPlayNetworking.registerGlobalReceiver(ShoutPayload.TYPE, (payload, context) -> {
			if (payload.pressed()) shout.startCharging(context.player());
			else shout.release(context.player());
		});
		ServerTickEvents.END_SERVER_TICK.register(server -> shout.tick(server));

		// "/rp2 shout [words]" shouts that many words as if the key were held; "/rp2 cooldown" clears your cooldown.
		CommandRegistrationCallback.EVENT.register((dispatcher, buildContext, selection) ->
				dispatcher.register(Commands.literal("rp2")
						.then(Commands.literal("shout")
								.executes(ctx -> {
									shout.shoutWords(ctx.getSource().getPlayerOrException(), shout.ability().words().size());
									return 1;
								})
								.then(Commands.argument("words", IntegerArgumentType.integer(1, 3)).executes(ctx -> {
									shout.shoutWords(ctx.getSource().getPlayerOrException(), IntegerArgumentType.getInteger(ctx, "words"));
									return 1;
								})))
						.then(Commands.literal("cooldown").executes(ctx -> {
							shout.resetCooldown(ctx.getSource().getPlayerOrException());
							return 1;
						}))));
	}

	/** The Dragonborn's shout: sampled from the player's Skyrim install if available, else the placeholder. */
	private static AbilityDefinition loadDragonbornShout() {
		JsonObject dragonborn = SampleCache.bundled("avatars/dragonborn");
		JsonObject avatar = dragonborn.getAsJsonObject("shout");
		String voiceType = dragonborn.has("voice_type") ? dragonborn.get("voice_type").getAsString() : "MaleEvenToned";
		String sampled = avatar.get("sampled").getAsString();
		var sampledShout = SampleCache.read(sampled);
		if (sampledShout.isPresent()) {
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
			return ability;
		}
		LOGGER.warn("No sampled shout at {}/{}.json; using the placeholder. Run the importer to sample it from Skyrim.",
				SampleCache.root(), sampled);
		return AbilityDefinition.parse(SampleCache.bundled("abilities/" + avatar.get("placeholder").getAsString()));
	}

	public static Identifier id(String path) {
		return Identifier.fromNamespaceAndPath(MOD_ID, path);
	}
}
