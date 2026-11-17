package readyplayer2.minecraft.client.avatar;

import com.google.gson.JsonObject;
import com.google.gson.JsonParser;
import com.mojang.blaze3d.vertex.PoseStack;
import net.minecraft.client.model.Model;
import net.minecraft.client.model.geom.ModelPart;
import net.minecraft.client.model.geom.PartPose;
import net.minecraft.client.model.player.PlayerModel;
import net.minecraft.client.renderer.texture.UvMapping;
import net.minecraft.client.resources.model.geometry.BakedQuad;
import net.minecraft.resources.Identifier;
import net.minecraft.world.item.ItemDisplayContext;
import org.joml.Matrix4f;
import org.joml.Quaternionf;
import org.joml.Vector3f;
import org.jspecify.annotations.Nullable;
import readyplayer2.minecraft.ReadyPlayer2;
import readyplayer2.minecraft.client.mixin.ModelPartAccessor;
import readyplayer2.minecraft.sampling.SampleCache;

import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashMap;
import java.util.IdentityHashMap;
import java.util.List;
import java.util.Map;

/**
 * Step 5d-5: Minecraft's pose sender for Steve (protocol/avatar-link.md sections 2 and 6). While Skyrim shows Steve, the
 * avatar capture (AvatarExporter) runs Minecraft's own drawing of the player every frame; each time it reaches a model,
 * Minecraft has just posed every model part ({@code setupAnim}). This reads each part's matrix there, exactly as
 * Minecraft is about to draw it, and sends it in the shared format: model space (feet, facing +Z), glTF axes, blocks.
 *
 * <p>Step 5d-5b: every model Minecraft draws for the player is read, not only the body: each armour piece, the cape, a
 * parrot on the shoulder, anything a layer (or another mod) adds. The body's bones are named by the part's path
 * ({@code head}, {@code right_arm/right_sleeve}), as the importer names them in {@code steve.glb}; another model's bones
 * get the model's name in front ({@code HumanoidModel#2:head}). Held items have no bones of their own: they ride rigidly
 * on the hand (or head) bone, as the spec says. What was drawn this frame goes to the live exporter
 * ({@link SteveExporter}), which writes the appearance file whenever the look changes; until its first file is written,
 * the importer's sampled {@code steve.glb} (same body bone names) is announced instead.
 *
 * <p>The capture's pose stack maps a part's own space (blocks) to Steve's model space, already in glTF axes (Minecraft's
 * Y-down, front -Z model is turned upside down, shifted 1.501 blocks and shrunk to 0.9375 by the player renderer). The
 * shared bone frame uses glTF directions and the appearance file's size, so each part matrix is followed by
 * diag(1, -1, -1) / renderScale (the same frame the importer builds, see MinecraftModelSampler.cs).
 */
public final class StevePoseSender {
	private static final String APPEARANCE = "steve";

	/** One bone this frame: a model part, in model space as Minecraft draws it now, and at rest (its initial pose). */
	record Bone(String name, int parent, Matrix4f now, Matrix4f rest) {}

	/** One model drawn with one texture this frame: a part of the appearance file. Its bones start at firstBone, in visit order. */
	record ModelDraw(String prefix, List<ModelPart> parts, int firstBone, @Nullable Identifier texture, @Nullable UvMapping uvMapping,
			int tint) {}

	/** One held or worn item this frame: its quads, rigid on a bone; fromBone maps item space to the bone's part space. */
	record ItemDraw(int bone, Matrix4f fromBone, List<BakedQuad> quads, int[] tints) {}

	private static final List<Bone> bones = new ArrayList<>();
	private static final List<ModelDraw> models = new ArrayList<>();
	private static final List<ItemDraw> items = new ArrayList<>();
	private static final Map<Model<?>, ModelDraw> visited = new IdentityHashMap<>();
	private static final Map<String, Integer> classCounts = new HashMap<>();
	private static String[] sentNames = new String[0];
	private static final float[] pose = new float[AvatarProto.MAX_POSE_BONES * 8];
	private static int skeletonVersion;
	private static int frame;
	private static int bodyRoot = -1;
	private static int overlay;  // AvatarProto.OVERLAY_* for the body this frame
	private static float renderScale = Float.NaN;
	private static String sampledPath = "";
	private static int lastBoneCount;

	private StevePoseSender() {}

	/** Called by the capture before Minecraft draws the player. */
	static void begin() {
		bones.clear();
		models.clear();
		items.clear();
		visited.clear();
		classCounts.clear();
		bodyRoot = -1;
		overlay = 0;
	}

	/**
	 * Called by the capture for every model Minecraft draws for the player, right after it posed the model. texture: the
	 * texture it is drawn with; null when it is not part of the look (an enchantment glint, an outline).
	 */
	static void model(Model<?> model, PoseStack poseStack, @Nullable Identifier texture, @Nullable UvMapping uvMapping, int tint,
			int overlayCoords) {
		ModelDraw known = visited.get(model);
		if (known == null) {
			boolean body = bodyRoot < 0 && model instanceof PlayerModel;
			String name = model.getClass().getSimpleName();
			int n = classCounts.merge(name, 1, Integer::sum);
			String prefix = body ? "" : name + "#" + n + ":";
			int first = bones.size();
			if (body) {
				bodyRoot = first;
				// Minecraft's hurt flash and white flash are overlay coordinates (OverlayTexture): sent as flags.
				if (((overlayCoords >>> 16) & 0xFFFF) < 8) overlay |= AvatarProto.OVERLAY_HURT;
				if ((overlayCoords & 0xFFFF) >= 8) overlay |= AvatarProto.OVERLAY_WHITE;
			}
			List<ModelPart> parts = new ArrayList<>();
			visit(model.root(), prefix, prefix + "root", -1, poseStack, new Matrix4f(poseStack.last().pose()), parts);
			known = new ModelDraw(prefix, parts, first, null, null, -1);
			visited.put(model, known);
		}
		if (texture != null) models.add(new ModelDraw(known.prefix(), known.parts(), known.firstBone(), texture, uvMapping, tint));
	}

	/** One part and its children, as ModelPart.render walks them (all of them, also hidden ones: the pose stays complete). */
	private static void visit(ModelPart part, String prefix, String path, int parent, PoseStack poseStack, Matrix4f restParent,
			List<ModelPart> parts) {
		poseStack.pushPose();
		part.translateAndRotate(poseStack);
		PartPose p = part.getInitialPose();  // the rest pose, as ModelPart.translateAndRotate would apply it
		Matrix4f rest = new Matrix4f(restParent).translate(p.x() / 16f, p.y() / 16f, p.z() / 16f);
		if (p.xRot() != 0 || p.yRot() != 0 || p.zRot() != 0) rest.rotate(new Quaternionf().rotationZYX(p.zRot(), p.yRot(), p.xRot()));
		if (p.xScale() != 1 || p.yScale() != 1 || p.zScale() != 1) rest.scale(p.xScale(), p.yScale(), p.zScale());
		int index = bones.size();
		bones.add(new Bone(path, parent, new Matrix4f(poseStack.last().pose()), rest));
		parts.add(part);
		for (Map.Entry<String, ModelPart> child : ((ModelPartAccessor) (Object) part).readyplayer2$children().entrySet()) {
			String childPath = parent < 0 ? prefix + child.getKey() : path + "/" + child.getKey();
			visit(child.getValue(), prefix, childPath, index, poseStack, rest, parts);
		}
		poseStack.popPose();
	}

	/**
	 * Called by the capture for every item Minecraft draws for the player (held items, a carved pumpkin on the head). The
	 * item rides on the body's hand bone (or head, or root), placed where Minecraft draws it now.
	 */
	static void item(PoseStack poseStack, ItemDisplayContext context, int[] tintLayers, List<BakedQuad> quads) {
		if (bodyRoot < 0 || quads.isEmpty()) return;
		String boneName = switch (context) {
			case THIRD_PERSON_RIGHT_HAND -> "right_arm";
			case THIRD_PERSON_LEFT_HAND -> "left_arm";
			case HEAD -> "head";
			default -> "root";
		};
		int bone = bodyRoot;
		for (int i = bodyRoot; i < bones.size(); i++) {
			if (bones.get(i).name().equals(boneName)) {
				bone = i;
				break;
			}
		}
		Matrix4f fromBone = new Matrix4f(bones.get(bone).now()).invert().mul(poseStack.last().pose());
		items.add(new ItemDraw(bone, fromBone, List.copyOf(quads), tintLayers.clone()));
	}

	/** Called by the capture after Minecraft drew the player: hands the look to the exporter and sends this frame's pose. */
	static void send() {
		if (bones.isEmpty()) return;
		if (Float.isNaN(renderScale)) loadAppearance();
		SteveExporter.frame(bones, models, items, renderScale);
		String[] now = new String[Math.min(bones.size(), AvatarProto.MAX_POSE_BONES)];
		for (int i = 0; i < now.length; i++) now[i] = bones.get(i).name();
		boolean newSkeleton = !Arrays.equals(now, sentNames);
		if (newSkeleton) {
			sentNames = now;
			skeletonVersion++;
			ReadyPlayer2.LOGGER.info("Steve pose: skeleton version {}, {} bones from {} models{}", skeletonVersion, now.length,
					visited.size(), bones.size() > now.length ? " (" + bones.size() + " wanted; the link holds " + now.length + ")" : "");
		}
		Matrix4f frameFix = frameFix(renderScale);
		Matrix4f m = new Matrix4f();
		Vector3f t = new Vector3f();
		Quaternionf q = new Quaternionf();
		Vector3f s = new Vector3f();
		for (int i = 0; i < now.length; i++) {
			bones.get(i).now().mul(frameFix, m);
			m.getTranslation(t);
			m.getNormalizedRotation(q);
			m.getScale(s);
			int o = i * 8;
			pose[o] = t.x; pose[o + 1] = t.y; pose[o + 2] = t.z;
			pose[o + 3] = q.x; pose[o + 4] = q.y; pose[o + 5] = q.z; pose[o + 6] = q.w;
			pose[o + 7] = (s.x + s.y + s.z) / 3f;
		}
		lastBoneCount = now.length;
		frame++;
		String live = SteveExporter.path();
		AvatarLink.writeMcPose(skeletonVersion, newSkeleton ? now : null, pose, now.length, frame,
				live != null ? SteveExporter.revision() : 1, overlay, live != null ? live : sampledPath);
	}

	/** The shared bone frame: glTF directions and the appearance file's size inside each part (see the class comment). */
	static Matrix4f frameFix(float renderScale) {
		return new Matrix4f().scaling(1 / renderScale, -1 / renderScale, -1 / renderScale);
	}

	/** The sampled appearance file and the renderer resize it was built with (written by the importer). */
	private static void loadAppearance() {
		Path folder = SampleCache.root().resolve("minecraft").resolve("avatar");
		sampledPath = folder.resolve(APPEARANCE + ".glb").toAbsolutePath().toString();
		renderScale = 0.9375f;
		try {
			JsonObject json = JsonParser.parseString(Files.readString(folder.resolve(APPEARANCE + ".json"))).getAsJsonObject();
			renderScale = json.get("render_scale").getAsFloat();
		} catch (Exception e) {
			ReadyPlayer2.LOGGER.warn("Steve pose: {}.json not found or unreadable (run importer\\run-importer.cmd --only steve); using 0.9375", APPEARANCE);
		}
		ReadyPlayer2.LOGGER.info("Steve pose: sampled appearance {} (render scale {})", sampledPath, renderScale);
	}

	// --- TEST ONLY (src/gametest) ---

	/** The newest live appearance file, once written and no export is pending; else null. */
	public static @Nullable String testLiveAppearance() {
		return SteveExporter.testBusy() ? null : SteveExporter.path();
	}

	/** The newest pose sent, in the stream format the drawers read (also when no link is open). */
	public static AvatarLink.@Nullable PoseFrame testLastPose() {
		if (lastBoneCount == 0) return null;
		AvatarLink.PoseFrame f = new AvatarLink.PoseFrame();
		f.skeletonVersion = 7000 + skeletonVersion;
		f.boneCount = lastBoneCount;
		f.frame = frame;
		f.names = Arrays.copyOf(sentNames, lastBoneCount);
		System.arraycopy(pose, 0, f.bones, 0, lastBoneCount * 8);
		return f;
	}
}
