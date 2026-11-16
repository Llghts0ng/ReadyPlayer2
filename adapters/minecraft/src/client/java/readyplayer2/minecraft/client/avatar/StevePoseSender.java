package readyplayer2.minecraft.client.avatar;

import com.google.gson.JsonObject;
import com.google.gson.JsonParser;
import com.mojang.blaze3d.vertex.PoseStack;
import net.minecraft.client.model.Model;
import net.minecraft.client.model.geom.ModelPart;
import net.minecraft.client.model.player.PlayerModel;
import org.joml.Matrix4f;
import org.joml.Quaternionf;
import org.joml.Vector3f;
import readyplayer2.minecraft.ReadyPlayer2;
import readyplayer2.minecraft.client.mixin.ModelPartAccessor;
import readyplayer2.minecraft.sampling.SampleCache;

import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.Map;

/**
 * Step 5d-5: Minecraft's pose sender for Steve (protocol/avatar-link.md sections 2 and 6). While Skyrim shows Steve, the
 * avatar capture (AvatarExporter) runs Minecraft's own drawing of the player every frame; when it reaches the player
 * model, Minecraft has just posed every model part ({@code setupAnim}). This reads each part's matrix there, exactly as
 * Minecraft is about to draw it, and sends it in the shared format: model space (feet, facing +Z), glTF axes, blocks.
 *
 * <p>Bones are named by the part's path ({@code head}, {@code right_arm/right_sleeve}), as the importer names them in
 * {@code cache/minecraft/avatar/steve.glb}, which Skyrim draws with this pose. For now the appearance file is that
 * sampled one (default skin); Minecraft's live export of the player's own look (skin, armour, held items) comes next.
 *
 * <p>The capture's pose stack maps a part's own space (blocks) to Steve's model space, already in glTF axes (Minecraft's
 * Y-down, front -Z model is turned upside down, shifted 1.501 blocks and shrunk to 0.9375 by the player renderer). The
 * shared bone frame uses glTF directions and the appearance file's size, so each part matrix is followed by
 * diag(1, -1, -1) / renderScale (the same frame the importer builds, see MinecraftModelSampler.cs).
 */
public final class StevePoseSender {
	private static final String APPEARANCE = "steve";
	private static final List<String> names = new ArrayList<>();
	private static final List<Matrix4f> matrices = new ArrayList<>();
	private static String[] sentNames = new String[0];
	private static float[] bones = new float[AvatarProto.MAX_POSE_BONES * 8];
	private static int skeletonVersion;
	private static int frame;
	private static boolean captured;
	private static float renderScale = Float.NaN;
	private static String appearancePath = "";

	private StevePoseSender() {}

	/** Called by the capture before Minecraft draws the player. */
	static void begin() {
		names.clear();
		matrices.clear();
		captured = false;
	}

	/** Called by the capture for every model Minecraft draws for the player, right after it posed the model. */
	static void model(Model<?> model, PoseStack poseStack) {
		if (captured || !(model instanceof PlayerModel)) return;  // the body; armour and cape layers come later
		captured = true;
		visit(model.root(), "root", poseStack);
	}

	private static void visit(ModelPart part, String path, PoseStack poseStack) {
		poseStack.pushPose();
		part.translateAndRotate(poseStack);
		names.add(path);
		matrices.add(new Matrix4f(poseStack.last().pose()));
		for (Map.Entry<String, ModelPart> child : ((ModelPartAccessor) (Object) part).readyplayer2$children().entrySet()) {
			visit(child.getValue(), path.equals("root") ? child.getKey() : path + "/" + child.getKey(), poseStack);
		}
		poseStack.popPose();
	}

	/** Called by the capture after Minecraft drew the player: sends this frame's pose. */
	static void send() {
		if (!captured || names.isEmpty()) return;
		if (Float.isNaN(renderScale)) loadAppearance();
		String[] now = names.toArray(String[]::new);
		boolean newSkeleton = !Arrays.equals(now, sentNames);
		if (newSkeleton) {
			sentNames = now;
			skeletonVersion++;
			ReadyPlayer2.LOGGER.info("Steve pose: skeleton version {}, {} bones", skeletonVersion, now.length);
		}
		Matrix4f frameFix = new Matrix4f().scaling(1 / renderScale, -1 / renderScale, -1 / renderScale);
		Matrix4f m = new Matrix4f();
		Vector3f t = new Vector3f();
		Quaternionf q = new Quaternionf();
		Vector3f s = new Vector3f();
		int count = Math.min(now.length, AvatarProto.MAX_POSE_BONES);
		for (int i = 0; i < count; i++) {
			matrices.get(i).mul(frameFix, m);
			m.getTranslation(t);
			m.getNormalizedRotation(q);
			m.getScale(s);
			int o = i * 8;
			bones[o] = t.x; bones[o + 1] = t.y; bones[o + 2] = t.z;
			bones[o + 3] = q.x; bones[o + 4] = q.y; bones[o + 5] = q.z; bones[o + 6] = q.w;
			bones[o + 7] = (s.x + s.y + s.z) / 3f;
		}
		AvatarLink.writeMcPose(skeletonVersion, newSkeleton ? now : null, bones, count, ++frame, 1, appearancePath);
	}

	/** The sampled appearance file and the renderer resize it was built with (written by the importer). */
	private static void loadAppearance() {
		Path folder = SampleCache.root().resolve("minecraft").resolve("avatar");
		appearancePath = folder.resolve(APPEARANCE + ".glb").toAbsolutePath().toString();
		renderScale = 0.9375f;
		try {
			JsonObject json = JsonParser.parseString(Files.readString(folder.resolve(APPEARANCE + ".json"))).getAsJsonObject();
			renderScale = json.get("render_scale").getAsFloat();
		} catch (Exception e) {
			ReadyPlayer2.LOGGER.warn("Steve pose: {}.json not found or unreadable (run importer\\run-importer.cmd --only steve); using 0.9375", APPEARANCE);
		}
		ReadyPlayer2.LOGGER.info("Steve pose: appearance {} (render scale {})", appearancePath, renderScale);
	}
}
