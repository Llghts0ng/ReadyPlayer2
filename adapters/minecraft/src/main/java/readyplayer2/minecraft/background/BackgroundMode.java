package readyplayer2.minecraft.background;

import java.util.HashMap;
import java.util.Map;
import java.util.Set;
import java.util.UUID;
import net.fabricmc.fabric.api.networking.v1.ServerPlayNetworking;
import net.minecraft.core.registries.Registries;
import net.minecraft.network.chat.Component;
import net.minecraft.resources.ResourceKey;
import net.minecraft.server.level.ServerLevel;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.level.Level;
import net.minecraft.world.phys.Vec3;
import readyplayer2.minecraft.ReadyPlayer2;

/**
 * Server half of background mode (master design 4.11, Phase 1b): parks the player in the empty
 * "limbo" dimension so there is almost nothing to simulate, and tells their client to stop drawing
 * the world and playing sound. Switching off puts the player back where they were.
 */
public final class BackgroundMode {
	public static final ResourceKey<Level> LIMBO = ResourceKey.create(Registries.DIMENSION, ReadyPlayer2.id("limbo"));

	private record Spot(ResourceKey<Level> dimension, Vec3 position, float yaw, float pitch) {}

	private static final Map<UUID, Spot> returnTo = new HashMap<>();

	private BackgroundMode() {}

	public static void enter(ServerPlayer player) {
		ServerLevel limbo = player.level().getServer().getLevel(LIMBO);
		if (limbo == null) {
			player.sendSystemMessage(Component.literal("Background mode: the limbo dimension is missing."));
			return;
		}
		if (!returnTo.containsKey(player.getUUID())) {
			returnTo.put(player.getUUID(), new Spot(player.level().dimension(), player.position(), player.getYRot(), player.getXRot()));
		}
		// The limbo floor is one barrier layer at the bottom of the world.
		player.teleportTo(limbo, 0.5, limbo.getMinY() + 1, 0.5, Set.of(), player.getYRot(), player.getXRot(), true);
		ServerPlayNetworking.send(player, new BackgroundPayload(true));
		ReadyPlayer2.LOGGER.info("Background mode on for {}", player.getName().getString());
	}

	/**
	 * A player who joins inside limbo with no return spot in memory was left there by an earlier session
	 * (the return spot is kept only in memory, so it is lost when Minecraft closes; owner's test, November 15,
	 * 2026: the world looked like a grey void). Send them to the world spawn. Called on join.
	 */
	public static void rescueIfStranded(ServerPlayer player) {
		if (!player.level().dimension().equals(LIMBO) || returnTo.containsKey(player.getUUID())) return;
		ReadyPlayer2.LOGGER.info("Background mode: {} joined inside limbo without a way back; sending them to spawn", player.getName().getString());
		leave(player);
	}

	public static void leave(ServerPlayer player) {
		ServerPlayNetworking.send(player, new BackgroundPayload(false));
		Spot spot = returnTo.remove(player.getUUID());
		// Not in background mode (for example a trip arriving in Minecraft when the player never
		// left): stay put. Only a player stuck in limbo without a return spot goes to spawn.
		if (spot == null && !player.level().dimension().equals(LIMBO)) return;
		ServerLevel level = spot == null ? player.level().getServer().overworld() : player.level().getServer().getLevel(spot.dimension());
		if (level == null) level = player.level().getServer().overworld();
		Vec3 at = spot == null ? Vec3.atBottomCenterOf(level.getRespawnData().pos()) : spot.position();
		player.teleportTo(level, at.x, at.y, at.z, Set.of(), spot == null ? 0 : spot.yaw(), spot == null ? 0 : spot.pitch(), true);
		ReadyPlayer2.LOGGER.info("Background mode off for {}", player.getName().getString());
	}
}
