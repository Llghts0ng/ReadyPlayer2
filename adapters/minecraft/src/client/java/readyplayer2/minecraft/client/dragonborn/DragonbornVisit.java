package readyplayer2.minecraft.client.dragonborn;

import net.minecraft.client.Minecraft;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.phys.Vec3;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import readyplayer2.minecraft.client.avatar.AvatarLink;

import static readyplayer2.minecraft.client.avatar.AvatarProto.*;

/**
 * Step 5d-7b (docs/research/minecraft-terrain-in-skyrim.md, item 8): the Dragonborn visiting Minecraft keeps Skyrim's own
 * movement (option A, owner, November 18, 2026). Skyrim moves him over Minecraft's terrain (sent by {@link TerrainSender})
 * and says where he is every frame; while it does, our player's own movement ({@code Player.travel}) is replaced by
 * Skyrim's place and facing (PlayerTravelMixin). Minecraft still sends the position to its server as usual, so the world,
 * other players and fall damage see him there. Draw him as the Dragonborn with {@code /dragonborn}.
 */
public final class DragonbornVisit {
	private static final Logger LOG = LoggerFactory.getLogger("ReadyPlayer2/DragonbornVisit");
	private static boolean following;
	private static int ticks;
	private static long lastReport;
	private static Vec3 lastTick;

	/** Where the last tick put him (DragonbornControls' smoothness check), or null. */
	static Vec3 lastTick() {
		return lastTick;
	}

	private DragonbornVisit() {}

	/** Called instead of Minecraft's own movement for each tick of our player. True: Skyrim moved him, skip Minecraft's. */
	public static boolean travel(Player player) {
		if (player != Minecraft.getInstance().player) return false;
		AvatarLink.DragonVisit v = AvatarLink.readDragonVisit();
		boolean active = v != null && v.active();
		if (active != following) {
			following = active;
			// The server stops second-guessing his moves (works on any server with our mod; DragonbornGuest).
			if (net.fabricmc.fabric.api.client.networking.v1.ClientPlayNetworking.canSend(readyplayer2.minecraft.network.DragonbornVisitPayload.TYPE))
				net.fabricmc.fabric.api.client.networking.v1.ClientPlayNetworking.send(new readyplayer2.minecraft.network.DragonbornVisitPayload(active));
			LOG.info(active ? "Dragonborn visit: our player now follows Skyrim's movement" : "Dragonborn visit: our player moves by itself again");
		}
		if (!active || (v.flags() & DV_DEAD) != 0) {  // step 6d-3: while he is dead, our player moves by itself (death, respawn)
			lastTick = null;
			return false;
		}
		// From last tick's place, not player.position(): DragonbornControls also moves him every frame (5d-7c smoothing).
		Vec3 before = lastTick != null ? lastTick : player.position();
		player.setPos(v.x(), v.y(), v.z());
		lastTick = player.position();
		player.setDeltaMovement(lastTick.subtract(before));  // this tick's movement, for Minecraft's walk animation and sounds
		// Facing and camera are set every frame from Skyrim's camera since 5d-7b2 (DragonbornControls), not once a tick here.
		player.setOnGround((v.flags() & DV_STANDING) != 0);
		player.setShiftKeyDown((v.flags() & DV_SNEAKING) != 0);
		player.setSprinting((v.flags() & DV_SPRINTING) != 0);
		if ((v.flags() & DV_STANDING) != 0) player.resetFallDistance();
		ticks++;
		long now = System.currentTimeMillis();
		if (now - lastReport > 5000) {
			lastReport = now;
			LOG.info("Dragonborn visit: following Skyrim at ({}, {}, {}), facing {} degrees, {}; {} ticks in the last 5 s (expected about 100)",
				String.format("%.2f", v.x()), String.format("%.2f", v.y()), String.format("%.2f", v.z()), String.format("%.0f", v.yaw()),
				(v.flags() & DV_STANDING) != 0 ? "standing" : "in the air", ticks);
			ticks = 0;
		}
		return true;
	}
}
