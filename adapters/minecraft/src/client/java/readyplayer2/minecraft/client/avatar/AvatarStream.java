package readyplayer2.minecraft.client.avatar;

import net.minecraft.client.Minecraft;
import readyplayer2.minecraft.ReadyPlayer2;

/**
 * Steps 5b and 5c: every frame, while Skyrim shows Steve, capture him exactly as Minecraft poses and animates
 * him (skin, armor, held items) and send him to Skyrim over the avatar link. Geometry streaming, adapted from
 * SkyCraft (master design 4.4 item 1a; docs/research/avatar-rendering.md).
 *
 * While Skyrim is the front window, Skyrim moves him (the visited world decides movement), so his walk is
 * driven by Skyrim's speed through Minecraft's own walk rules (vanilla WalkAnimationState: per tick, the
 * target is 4 x blocks moved, at most 1; the swing speed closes 40% of the gap to it; the swing position
 * advances by the speed). When Minecraft is in front, Minecraft's own movement drives him as usual.
 *
 * Called from Minecraft's main loop (MinecraftAvatarMixin), which also runs in background mode: the capture
 * draws nothing, it records what would be drawn.
 */
public final class AvatarStream {
	private static final float UNITS_PER_BLOCK = 70.0F;

	private static SkyAtlas atlas;
	private static long frames;
	private static long nextReport;
	private static boolean drivenBySkyrim;
	private static float walkPos, walkPosOld, walkSpeed;
	private static double tickCarry;
	private static long lastNanos;

	private AvatarStream() {}

	static boolean drivenBySkyrim() {
		return drivenBySkyrim;
	}

	static float walkPosition(float partialTick) {
		return walkPosOld + (walkPos - walkPosOld) * (float) tickCarry;
	}

	static float walkSpeed() {
		return walkSpeed;
	}

	/** Minecraft's walk rules, run at 20 ticks a second from Skyrim's speed. */
	private static void advanceWalk() {
		long now = System.nanoTime();
		double seconds = lastNanos == 0 ? 0 : Math.min(0.25, (now - lastNanos) / 1e9);
		lastNanos = now;
		float blocksPerTick = AvatarLink.skyrimSpeed() / UNITS_PER_BLOCK / 20.0F;
		float target = Math.min(blocksPerTick * 4.0F, 1.0F);
		tickCarry += seconds * 20.0;
		while (tickCarry >= 1.0) {
			tickCarry -= 1.0;
			walkPosOld = walkPos;
			walkSpeed += (target - walkSpeed) * 0.4F;
			walkPos += walkSpeed;
		}
	}

	public static void frame(Minecraft minecraft) {
		AvatarLink.poll();
		// Only while Skyrim shows Steve (owner's test 1: Steve only needs sending while he is in Skyrim).
		if (minecraft.player == null || minecraft.level == null || !AvatarLink.wanted()) {
			lastNanos = 0;
			return;
		}
		drivenBySkyrim = !minecraft.isWindowActive();
		advanceWalk();
		if (atlas == null || atlas.stale(minecraft)) {
			atlas = SkyAtlas.build(minecraft);  // held items and blocks; sending it to Skyrim comes later
		}
		AvatarExporter.frame(minecraft, atlas, minecraft.getDeltaTracker().getGameTimeDeltaPartialTick(false));
		frames++;
		long now = System.currentTimeMillis();
		if (now >= nextReport) {
			if (nextReport != 0) {
				ReadyPlayer2.LOGGER.info("Avatar link: sent Steve {} times in the last 10 seconds ({}; Skyrim speed {} units/s)", frames,
					drivenBySkyrim ? "moved by Skyrim" : "moved by Minecraft", Math.round(AvatarLink.skyrimSpeed()));
			}
			frames = 0;
			nextReport = now + 10_000;
		}
	}
}
