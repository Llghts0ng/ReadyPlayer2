// Adapted from SkyCraft's client/SkyClient.java (https://github.com/chasmlol/SkyCraft), Copyright (c) 2026 chasmlol,
// MIT License; see third_party/skycraft.md. Changes for Ready Player-2 are GPL-3.0-or-later.
package readyplayer2.minecraft.client.visit;

import net.fabricmc.fabric.api.client.networking.v1.ClientPlayNetworking;
import net.minecraft.client.Minecraft;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.phys.Vec3;
import readyplayer2.minecraft.ReadyPlayer2;
import readyplayer2.minecraft.background.BackgroundMode;
import readyplayer2.minecraft.background.VisitPlacePayload;
import readyplayer2.minecraft.client.avatar.AvatarLink;
import readyplayer2.minecraft.client.avatar.AvatarProto;
import readyplayer2.minecraft.client.avatar.SkyrimControls;
import readyplayer2.minecraft.visit.SkyrimWater;

/**
 * Step 5e-4, Minecraft movement (master design principle 5): while Steve is on a trip to Skyrim (his Minecraft body is in
 * the "away" dimension) and Skyrim shows him and drives Minecraft's input (SkyrimControls), Minecraft's own movement
 * moves him: walking, sprinting, jumping, sneaking and falling run unchanged against Skyrim's collision (SkyrimCollision),
 * and Skyrim's player follows him as a puppet (adapters/skyrim/src/StevePuppet.cpp). The away dimension uses Skyrim's
 * coordinates (1 block = 70 Skyrim units).
 *
 * Skyrim decides where he is after doors, loads and fast travel (its teleportSeq): Minecraft puts him there and holds him
 * still until Skyrim's ground around him has arrived, then tells Skyrim (teleportAck) and lets him go. Where he looks
 * comes from Skyrim's camera (the mouse stays Skyrim's).
 */
public final class SteveVisit {
	private static final long HOLD_TIMEOUT_MS = 6000;

	private static boolean wanted;
	private static int lastTeleportSeq;
	private static int teleportAck;
	private static Vec3 holdPos;  // held here until Skyrim's ground has arrived
	private static long holdSince;
	private static Vec3 freezePos;  // away but not driven by Skyrim: stand still (no falling into the empty dimension)
	private static Player lastPlayer;
	private static long qpcFreq;
	private static boolean moving;
	private static boolean wasInWater;

	private SteveVisit() {}

	/** Minecraft's movement moves Steve in Skyrim right now (he has arrived and is not held). */
	public static boolean moving() {
		return moving;
	}

	/** Steve's movement collides with Skyrim's triangles (EntityCollideMixin): while he is away and Skyrim sent them. */
	public static boolean collidesWithSkyrim(LocalPlayer player) {
		return player.level().dimension().equals(BackgroundMode.AWAY) && SkyrimCollision.active();
	}

	/** Start of each frame, after Skyrim's input was played in: he looks where Skyrim's camera looks. */
	public static void beginFrame(Minecraft minecraft) {
		LocalPlayer player = minecraft.player;
		if (!wanted || player == null || minecraft.gui.screen() != null) return;
		float yaw = AvatarLink.lookYaw() + 180.0F;  // Skyrim heading (clockwise from north) -> Minecraft yaw (0 south)
		float pitch = Math.clamp(AvatarLink.lookPitch(), -90.0F, 90.0F);
		player.setYRot(yaw);
		player.setXRot(pitch);
		player.yRotO = yaw;
		player.xRotO = pitch;
	}

	/** End of each client tick (20 a second). */
	public static void endTick(Minecraft minecraft) {
		if (AvatarLink.segment() != null) SkyrimCollision.startConsumer();
		LocalPlayer player = minecraft.player;
		if (player != lastPlayer) {  // joined, respawned or changed dimension: a fresh start
			lastPlayer = player;
			freezePos = null;
			holdPos = null;
			wanted = false;
		}
		boolean away = player != null && minecraft.level != null && player.level().dimension().equals(BackgroundMode.AWAY);
		AvatarLink.SkyVisit sky = away ? AvatarLink.readSkyVisit() : null;
		boolean wantNow = away && sky != null && sky.inGame() && SkyrimControls.active();
		if (wantNow != wanted) {
			wanted = wantNow;
			ReadyPlayer2.LOGGER.info("Steve visit: {}", wantNow ? "Minecraft's movement takes Steve over in Skyrim" : "Minecraft no longer moves Steve");
			if (wantNow) lastTeleportSeq = sky.teleportSeq() - 1;  // go to where Skyrim's player is now
			holdPos = null;
			freezePos = null;
		}
		moving = false;
		refreshWater();
		SkyrimGround.set(wanted && sky != null ? sky.groundMaterial() : 0);  // step 5e-3: Steve's footsteps
		if (!away) return;
		if (!wanted) {
			// Away, but Skyrim does not drive him (Skyrim is in the back, or Steve is hidden): keep him where he is.
			if (freezePos == null) freezePos = player.position();
			hold(player, freezePos);
			publish(minecraft, player, 0);
			return;
		}
		if (sky.teleportSeq() != lastTeleportSeq && !sky.loading()) {
			lastTeleportSeq = sky.teleportSeq();
			teleportAck = sky.teleportSeq();
			place(player, sky);
		}
		holdUntilGround(player, sky);
		moving = holdPos == null;
		int flags = AvatarProto.MCV_WANTS_TO_MOVE;
		if (player.onGround()) flags |= AvatarProto.MCV_ON_GROUND;
		if (player.isShiftKeyDown()) flags |= AvatarProto.MCV_SNEAKING;
		if (player.isSprinting()) flags |= AvatarProto.MCV_SPRINTING;
		if (player.isSwimming()) flags |= AvatarProto.MCV_SWIMMING;
		publish(minecraft, player, flags);
		boolean inWater = player.isInWater();
		if (inWater != wasInWater) {
			wasInWater = inWater;
			ReadyPlayer2.LOGGER.info("Steve visit: {} Skyrim's water (feet at y {}, surface here {}, air {})", inWater ? "in" : "out of",
				String.format("%.2f", player.getY()), String.format("%.2f", SkyrimWater.surfaceAt(player.getBlockX(), player.getBlockZ())),
				player.getAirSupply());
		}
	}

	/** Skyrim's water around Steve for Minecraft's physics (SkyrimWater), while Minecraft moves him in Skyrim. */
	private static void refreshWater() {
		if (!wanted) {
			SkyrimWater.clear();
			return;
		}
		float[] surface = new float[AvatarProto.WATER_GRID_SIZE * AvatarProto.WATER_GRID_SIZE];
		int[] origin = AvatarLink.readWaterGrid(surface);
		if (origin != null) SkyrimWater.set(origin[0], origin[1], AvatarProto.WATER_GRID_SIZE, surface);
	}

	private static void place(LocalPlayer player, AvatarLink.SkyVisit sky) {
		player.setPos(sky.x(), sky.y(), sky.z());
		player.setDeltaMovement(Vec3.ZERO);
		player.resetFallDistance();
		player.setYRot(sky.yaw());
		player.setXRot(sky.pitch());
		if (ClientPlayNetworking.canSend(VisitPlacePayload.TYPE)) {
			ClientPlayNetworking.send(new VisitPlacePayload(sky.x(), sky.y(), sky.z(), sky.yaw(), sky.pitch()));
		}
		holdPos = new Vec3(sky.x(), sky.y(), sky.z());
		holdSince = System.currentTimeMillis();
		ReadyPlayer2.LOGGER.info("Steve visit: placed at Skyrim's player ({}, {}, {}); waiting for Skyrim's ground", Math.round(sky.x()), Math.round(sky.y()),
			Math.round(sky.z()));
	}

	/** Holds him still until Skyrim's ground around him has arrived (or a timeout, when Skyrim's player is in the air). */
	private static void holdUntilGround(LocalPlayer player, AvatarLink.SkyVisit sky) {
		if (holdPos == null) return;
		if (sky.loading()) {
			hold(player, holdPos);
			return;
		}
		int bx = (int) Math.floor(holdPos.x), by = (int) Math.floor(holdPos.y), bz = (int) Math.floor(holdPos.z);
		boolean known = SkyrimCollision.isKnown(bx, by - 1, bz) && SkyrimCollision.isKnown(bx, by, bz)
			&& SkyrimCollision.isKnown(bx, by - SkyrimCollision.REGION_SIZE, bz);
		long waited = System.currentTimeMillis() - holdSince;
		if (known && (SkyrimCollision.hasGroundBelow(holdPos.x, holdPos.y, holdPos.z, 12) || waited > HOLD_TIMEOUT_MS) || waited > 3 * HOLD_TIMEOUT_MS) {
			// Skyrim's feet can sit a little inside the ground; Minecraft never pushes out of a shape, so lift him out first.
			double ground = SkyrimCollider.groundAt(holdPos.x, holdPos.y, holdPos.z, 2.5);
			if (!Double.isNaN(ground) && ground > holdPos.y) player.setPos(holdPos.x, ground, holdPos.z);
			ReadyPlayer2.LOGGER.info("Steve visit: Skyrim's ground arrived after {} ms ({} triangles); Minecraft moves Steve", waited,
				SkyrimCollision.triangleCount());
			holdPos = null;
			return;
		}
		hold(player, holdPos);
	}

	private static void hold(LocalPlayer player, Vec3 at) {
		player.setDeltaMovement(Vec3.ZERO);
		player.setPos(at.x, at.y, at.z);
		player.xo = at.x;
		player.yo = at.y;
		player.zo = at.z;
		player.resetFallDistance();
	}

	/**
	 * Hands Skyrim the raw physics tick (feet before and after it) stamped with QueryPerformanceCounter; Skyrim
	 * interpolates between ticks on its own frame clock, as Minecraft's renderer does with partial ticks.
	 */
	private static void publish(Minecraft minecraft, LocalPlayer player, int flags) {
		if (qpcFreq == 0) qpcFreq = AvatarLink.qpcFrequency();
		float tickMs = minecraft.level != null ? minecraft.level.tickRateManager().millisecondsPerTick() : 50.0F;
		float remainder = minecraft.getDeltaTracker().getGameTimeDeltaPartialTick(false);
		long tickQpc = AvatarLink.qpc() - (long) (remainder * tickMs * qpcFreq / 1000.0);
		int ack = holdPos == null ? teleportAck : teleportAck - 1;  // not "arrived" while held
		AvatarLink.writeMcVisit(flags, ack, tickQpc, player.xo, player.yo, player.zo, player.getX(), player.getY(), player.getZ(), tickMs, fov(minecraft, player));
		if (moving) report(player);
	}

	private static float fovModifier = 1.0F;

	/**
	 * Minecraft's field of view as its camera would have it (vanilla Camera.tickFov and calculateFov): the FOV setting
	 * times the player's modifier (sprinting, speed effects, drawing a bow), eased halfway each tick. Computed here because
	 * Minecraft's camera is not updated while it draws no world. Skyrim's camera uses it (owner's test: sprint felt slow).
	 */
	private static float fov(Minecraft minecraft, LocalPlayer player) {
		var options = minecraft.options;
		float target = player.getFieldOfViewModifier(options.getCameraType().isFirstPerson(), options.fovEffectScale().get().floatValue());
		fovModifier = Math.clamp(fovModifier + (target - fovModifier) * 0.5F, 0.1F, 1.5F);
		return options.fov().get().intValue() * fovModifier;
	}

	private static long nextReport;
	private static double distance;
	private static int ticks, sprintTicks;

	/** Every 10 seconds while moving: how fast, how often sprinting, and the food level (sprinting needs more than 6). */
	private static void report(LocalPlayer player) {
		distance += Math.hypot(player.getX() - player.xo, player.getZ() - player.zo);
		ticks++;
		if (player.isSprinting()) sprintTicks++;
		long now = System.currentTimeMillis();
		if (nextReport == 0) nextReport = now + 10_000;
		if (now < nextReport) return;
		ReadyPlayer2.LOGGER.info("Steve visit: in 10 s, {} blocks/s on average, sprinting {}% of ticks, food {}, field of view {}",
			String.format("%.2f", distance / Math.max(1, ticks) * 20.0), Math.round(100.0 * sprintTicks / Math.max(1, ticks)), player.getFoodData().getFoodLevel(),
			Math.round(minecraft().options.fov().get() * fovModifier));
		distance = 0;
		ticks = sprintTicks = 0;
		nextReport = now + 10_000;
	}

	private static Minecraft minecraft() {
		return Minecraft.getInstance();
	}
}
