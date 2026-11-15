package readyplayer2.minecraft.client.avatar;

import net.minecraft.client.Minecraft;
import readyplayer2.minecraft.ReadyPlayer2;

/**
 * Step 5b-1: every frame, while a Skyrim with our plugin is running, capture Steve exactly as Minecraft
 * poses and animates him (skin, armor, held items) and send him to Skyrim over the avatar link. Skyrim
 * will draw him in place of its own player body (5b-2). Geometry streaming, adapted from SkyCraft
 * (master design 4.4 item 1a; docs/research/avatar-rendering.md).
 *
 * Called from Minecraft's main loop (MinecraftAvatarMixin), which runs also in background mode, when
 * the 3D world is not drawn: the capture does not draw anything, it records what would be drawn.
 */
public final class AvatarStream {
	private static SkyAtlas atlas;
	private static long frames;
	private static long nextReport;

	private AvatarStream() {}

	public static void frame(Minecraft minecraft) {
		AvatarLink.poll();
		// Only while Skyrim shows Steve (owner's test 1: capturing during normal Minecraft play was suspected of
		// leaving Minecraft's own world grey; Steve only needs sending while he is in Skyrim anyway).
		if (minecraft.player == null || minecraft.level == null || !AvatarLink.wanted()) return;
		if (atlas == null || atlas.stale(minecraft)) {
			atlas = SkyAtlas.build(minecraft);  // held items and blocks; sending it to Skyrim comes with 5b-2
		}
		AvatarExporter.frame(minecraft, atlas, minecraft.getDeltaTracker().getGameTimeDeltaPartialTick(false));
		frames++;
		long now = System.currentTimeMillis();
		if (now >= nextReport) {
			if (nextReport != 0) ReadyPlayer2.LOGGER.info("Avatar link: sent Steve {} times in the last 10 seconds", frames);
			frames = 0;
			nextReport = now + 10_000;
		}
	}
}
