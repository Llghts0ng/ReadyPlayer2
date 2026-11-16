package readyplayer2.minecraft.client.dragonborn;

import com.mojang.blaze3d.vertex.PoseStack;
import net.fabricmc.fabric.api.client.command.v2.ClientCommandRegistrationCallback;
import net.fabricmc.fabric.api.client.command.v2.ClientCommands;
import net.minecraft.client.Minecraft;
import net.minecraft.client.renderer.SubmitNodeCollector;
import net.minecraft.client.renderer.entity.LivingEntityRenderer;
import net.minecraft.client.renderer.entity.state.AvatarRenderState;
import net.minecraft.network.chat.Component;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import readyplayer2.minecraft.sampling.SampleCache;

/**
 * Step 5d-2: the local player drawn as the Dragonborn (the mirror of Skyrim's Y key for Steve).
 *
 * <p>TEMPORARY TEST COMMAND, typed in Minecraft chat: {@code /dragonborn} switches it on and off. Press F5 to see
 * yourself. He stands in the skeleton's rest pose until Skyrim streams his pose (step 5d-3). Later the switch is made
 * by the trip itself (a Dragonborn visiting Minecraft), and other players' Dragonborns are drawn the same way.
 */
public final class DragonbornMode {
	private static final Logger LOG = LoggerFactory.getLogger("ReadyPlayer2/Dragonborn");
	private static boolean on;
	private static DragonbornRenderer renderer;
	private static long drawNanos;
	private static int draws;
	private static long lastReport;

	private DragonbornMode() {}

	public static void register() {
		ClientCommandRegistrationCallback.EVENT.register((dispatcher, buildContext) -> dispatcher.register(
				ClientCommands.literal("dragonborn").executes(ctx -> {
					toggle(Minecraft.getInstance());
					return 1;
				})));
	}

	private static void toggle(Minecraft client) {
		if (on) {
			on = false;
			say(client, "Dragonborn body off.");
			return;
		}
		if (renderer == null) {
			try {
				long start = System.nanoTime();
				DragonbornModel model = DragonbornModel.load(SampleCache.root().resolve("skyrim").resolve("avatar").resolve("dragonborn.glb"));
				renderer = new DragonbornRenderer(model);
				String loaded = String.format("Dragonborn body loaded in %d ms: %d parts, %d vertices, %d triangles, %d bones.",
						(System.nanoTime() - start) / 1_000_000, model.parts.size(), model.vertexCount, model.triangleCount,
						model.jointNames.length);
				LOG.info(loaded);
				say(client, loaded);
			} catch (Exception e) {
				LOG.error("Dragonborn body could not be loaded", e);
				say(client, "Dragonborn body could not be loaded: " + e.getMessage());
				return;
			}
		}
		on = true;
		say(client, "Dragonborn body on. Press F5 to see yourself.");
	}

	private static void say(Minecraft client, String text) {
		if (client.player != null) client.player.sendSystemMessage(Component.literal(text));
	}

	/**
	 * Called at the start of every living entity's drawing. Returns true when it drew the Dragonborn instead, so the
	 * normal body must be skipped.
	 */
	public static boolean draw(AvatarRenderState state, PoseStack poseStack, SubmitNodeCollector collector) {
		if (!on || renderer == null) return false;
		Minecraft client = Minecraft.getInstance();
		if (client.player == null || state.id != client.player.getId()) return false;
		long start = System.nanoTime();
		int overlay = LivingEntityRenderer.getOverlayCoords(state, 0);
		renderer.submit(poseStack, collector, state.bodyRot, renderer.rest(), state.lightCoords, overlay);
		drawNanos += System.nanoTime() - start;
		draws++;
		long now = System.currentTimeMillis();
		if (now - lastReport > 10_000) {
			LOG.info("Dragonborn drawn {} times in 10 s, {} microseconds each (skinning and submitting)",
					draws, draws == 0 ? 0 : drawNanos / draws / 1000);
			drawNanos = 0;
			draws = 0;
			lastReport = now;
		}
		return true;
	}
}
