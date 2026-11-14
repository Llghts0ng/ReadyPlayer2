package readyplayer2.minecraft;

import net.fabricmc.api.ModInitializer;
import net.fabricmc.fabric.api.command.v2.CommandRegistrationCallback;
import net.fabricmc.fabric.api.networking.v1.PayloadTypeRegistry;
import net.fabricmc.fabric.api.networking.v1.ServerPlayNetworking;
import net.minecraft.commands.Commands;
import net.minecraft.resources.Identifier;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import readyplayer2.minecraft.ability.AbilityDefinition;
import readyplayer2.minecraft.ability.AbilityExecutor;
import readyplayer2.minecraft.network.ShoutPayload;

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
		AbilityDefinition definition = AbilityDefinition.loadBundled("force_shout");
		shout = new AbilityExecutor(definition);
		LOGGER.info("Loaded ability '{}' with {} effect(s)", definition.id(), definition.effects().size());

		// The client sends this message when the player presses the shout key.
		PayloadTypeRegistry.serverboundPlay().register(ShoutPayload.TYPE, ShoutPayload.CODEC);
		ServerPlayNetworking.registerGlobalReceiver(ShoutPayload.TYPE,
				(payload, context) -> shout.tryUse(context.player()));

		// "/rp2 shout" does the same thing; handy for testing without the key.
		CommandRegistrationCallback.EVENT.register((dispatcher, buildContext, selection) ->
				dispatcher.register(Commands.literal("rp2")
						.then(Commands.literal("shout").executes(ctx -> {
							shout.tryUse(ctx.getSource().getPlayerOrException());
							return 1;
						}))));
	}

	public static Identifier id(String path) {
		return Identifier.fromNamespaceAndPath(MOD_ID, path);
	}
}
