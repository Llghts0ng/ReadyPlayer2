package readyplayer2.minecraft.background;

import java.util.HashMap;
import java.util.Map;
import java.util.Set;
import java.util.UUID;
import net.fabricmc.fabric.api.networking.v1.ServerPlayNetworking;
import net.minecraft.core.registries.Registries;
import net.minecraft.network.chat.Component;
import net.minecraft.resources.ResourceKey;
import net.minecraft.server.MinecraftServer;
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
	/**
	 * Where the player is parked while away (step 5e-4): an empty dimension 2048 blocks tall (min y -1024), so that while
	 * visiting Skyrim, Steve can stand at Skyrim's own coordinates (1 block = 70 Skyrim units) and walk there with
	 * Minecraft's movement against Skyrim's collision. Replaces "limbo" (384 blocks tall, too low for Skyrim's mountains).
	 */
	public static final ResourceKey<Level> AWAY = ResourceKey.create(Registries.DIMENSION, ReadyPlayer2.id("away"));
	/** The old parking dimension, still registered so a player saved inside it is rescued (rescueIfStranded). */
	public static final ResourceKey<Level> LIMBO = ResourceKey.create(Registries.DIMENSION, ReadyPlayer2.id("limbo"));

	private record Spot(ResourceKey<Level> dimension, Vec3 position, float yaw, float pitch) {}

	private static final Map<UUID, Spot> returnTo = new HashMap<>();

	private BackgroundMode() {}

	public static void enter(ServerPlayer player) {
		ServerLevel limbo = player.level().getServer().getLevel(AWAY);
		if (limbo == null) {
			player.sendSystemMessage(Component.literal("Background mode: the away dimension is missing."));
			return;
		}
		if (!returnTo.containsKey(player.getUUID())) {
			returnTo.put(player.getUUID(), new Spot(player.level().dimension(), player.position(), player.getYRot(), player.getXRot()));
		}
		// The floor is one barrier layer at the bottom of the world. A failure here once ended the trip half done with no
		// error in the log (owner's test, November 15, 2026): log it in full, and still switch the client over.
		try {
			player.teleportTo(limbo, 0.5, limbo.getMinY() + 1, 0.5, Set.of(), player.getYRot(), player.getXRot(), true);
		} catch (RuntimeException e) {
			ReadyPlayer2.LOGGER.error("Background mode: moving {} to the away dimension failed", player.getName().getString(), e);
		}
		ServerPlayNetworking.send(player, new BackgroundPayload(true));
		ReadyPlayer2.LOGGER.info("Background mode on for {}", player.getName().getString());
	}

	/**
	 * A player who joins inside the away dimension (or the old limbo) with no return spot in memory was left there by an
	 * earlier session (the return spot is kept only in memory, so it is lost when Minecraft closes; owner's test, November
	 * 15, 2026: the world looked like a grey void). Send them to the world spawn. Called on join, but the move waits a few
	 * ticks: moving a player to another dimension while they are still joining left the server's chunk tracking broken, so
	 * the next trip's move failed ("chunkPlayers is null") and Minecraft hung on "Loading terrain" (owner's test, November 15).
	 */
	public static void rescueIfStranded(ServerPlayer player) {
		if (!isParked(player) || returnTo.containsKey(player.getUUID())) return;
		pendingRescue.put(player.getUUID(), RESCUE_DELAY_TICKS);
	}

	private static final int RESCUE_DELAY_TICKS = 5;
	private static final Map<UUID, Integer> pendingRescue = new HashMap<>();

	/** End of each server tick: carries out rescues whose wait is over. */
	public static void tick(MinecraftServer server) {
		if (pendingRescue.isEmpty()) return;
		var it = pendingRescue.entrySet().iterator();
		while (it.hasNext()) {
			var entry = it.next();
			if (entry.getValue() > 1) {
				entry.setValue(entry.getValue() - 1);
				continue;
			}
			it.remove();
			ServerPlayer player = server.getPlayerList().getPlayer(entry.getKey());
			if (player == null || player.hasDisconnected() || !isParked(player) || returnTo.containsKey(player.getUUID())) continue;
			ReadyPlayer2.LOGGER.info("Background mode: {} joined inside {} without a way back; sending them to spawn", player.getName().getString(),
				player.level().dimension().identifier());
			try {
				leave(player);
			} catch (RuntimeException e) {
				ReadyPlayer2.LOGGER.error("Background mode: sending {} to spawn failed", player.getName().getString(), e);
			}
		}
	}

	private static boolean isParked(ServerPlayer player) {
		var dimension = player.level().dimension();
		return dimension.equals(AWAY) || dimension.equals(LIMBO);
	}

	/** True while any player is away (their visited world's ground is only known to their own client). */
	public static boolean anyoneAway() {
		return !returnTo.isEmpty();
	}

	/**
	 * Step 5e-4: the client asks to put the player where the visited world has them (after a door, a load, fast
	 * travel). Only inside the away dimension, so it can never move a player around their real world.
	 */
	public static void placeWhileAway(ServerPlayer player, VisitPlacePayload place) {
		if (!player.level().dimension().equals(AWAY)) return;
		ServerLevel level = (ServerLevel) player.level();
		double y = Math.clamp(place.y(), level.getMinY() + 1, level.getMaxY() - 2);
		player.teleportTo(level, place.x(), y, place.z(), Set.of(), place.yaw(), place.pitch(), true);
		player.resetFallDistance();
	}

	public static void leave(ServerPlayer player) {
		ServerPlayNetworking.send(player, new BackgroundPayload(false));
		Spot spot = returnTo.remove(player.getUUID());
		// Not in background mode (for example a trip arriving in Minecraft when the player never
		// left): stay put. Only a player stuck in limbo without a return spot goes to spawn.
		if (spot == null && !isParked(player)) return;
		ServerLevel level = spot == null ? player.level().getServer().overworld() : player.level().getServer().getLevel(spot.dimension());
		if (level == null) level = player.level().getServer().overworld();
		Vec3 at = spot == null ? Vec3.atBottomCenterOf(level.getRespawnData().pos()) : spot.position();
		player.teleportTo(level, at.x, at.y, at.z, Set.of(), spot == null ? 0 : spot.yaw(), spot == null ? 0 : spot.pitch(), true);
		ReadyPlayer2.LOGGER.info("Background mode off for {}", player.getName().getString());
	}
}
