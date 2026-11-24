package readyplayer2.minecraft.client.dragonborn;

import com.mojang.blaze3d.vertex.PoseStack;
import net.fabricmc.fabric.api.client.command.v2.ClientCommandRegistrationCallback;
import net.fabricmc.fabric.api.client.command.v2.ClientCommands;
import net.minecraft.client.Minecraft;
import net.minecraft.client.renderer.SubmitNodeCollector;
import net.minecraft.client.renderer.entity.LivingEntityRenderer;
import net.minecraft.client.renderer.entity.state.AvatarRenderState;
import net.minecraft.network.chat.Component;
import org.joml.Matrix4f;
import org.joml.Quaternionf;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import readyplayer2.minecraft.client.avatar.AvatarLink;
import readyplayer2.minecraft.sampling.SampleCache;

import java.util.ArrayList;
import java.nio.file.Path;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

/**
 * Step 5d-2: the local player drawn as the Dragonborn (the mirror of Skyrim's Y key for Steve). Step 5d-3: posed by
 * Skyrim's pose stream (protocol/avatar-link.md) while Skyrim runs; the skeleton's rest pose otherwise.
 *
 * <p>TEMPORARY TEST COMMAND, typed in Minecraft chat: {@code /dragonborn} switches it on and off. Press F5 to see
 * yourself. Later the switch is made by the trip itself (a Dragonborn visiting Minecraft), and other players'
 * Dragonborns are drawn the same way.
 */
public final class DragonbornMode {
	private static final Logger LOG = LoggerFactory.getLogger("ReadyPlayer2/Dragonborn");
	private static boolean on;
	private static DragonbornRenderer renderer;
	private static String shown = "";
	private static final Map<String, DragonbornRenderer> loaded = new HashMap<>();
	private static long drawNanos;
	private static int draws;
	private static long lastReport;

	private DragonbornMode() {}

	public static void register() {
		ClientCommandRegistrationCallback.EVENT.register((dispatcher, buildContext) -> dispatcher.register(
				ClientCommands.literal("dragonborn")
						.executes(ctx -> {
							toggle(Minecraft.getInstance(), "dragonborn");
							return 1;
						})
						// TEMPORARY (step 5d-4): the same drawer shows Steve as sampled from the Minecraft install, to show
						// that one drawer draws every character (protocol/avatar-link.md section 1).
						.then(ClientCommands.literal("steve").executes(ctx -> {
							toggle(Minecraft.getInstance(), "steve");
							return 1;
						}))));
	}

	private static Path file(String which) {
		Path test = testFiles.get(which);
		if (test != null) return test;
		return which.equals("steve")
				? SampleCache.root().resolve("minecraft").resolve("avatar").resolve("steve.glb")
				: SampleCache.root().resolve("skyrim").resolve("avatar").resolve("dragonborn.glb");
	}

	private static void toggle(Minecraft client, String which) {
		if (on && which.equals(shown)) {
			on = false;
			AvatarLink.setWantPose(false);
			say(client, "Avatar body off.");
			return;
		}
		DragonbornRenderer next = load(client, which);
		if (next == null) return;
		renderer = next;
		shown = which;
		mappedVersion = -1;  // match the pose stream's bones to this body's joints again
		on = true;
		say(client, "Body \"" + which + "\" on. Press F5 to see yourself.");
	}

	/** The body's drawer, loaded once and kept (render thread: it uploads textures). Null when it cannot be loaded. */
	private static DragonbornRenderer load(Minecraft client, String which) {
		DragonbornRenderer next = loaded.get(which);
		if (next != null) return next;
		try {
			long start = System.nanoTime();
			DragonbornModel model = DragonbornModel.load(file(which), which);
			next = new DragonbornRenderer(model);
			loaded.put(which, next);
			String text = String.format("Body \"%s\" loaded in %d ms: %d parts, %d vertices, %d triangles, %d bones.", which,
					(System.nanoTime() - start) / 1_000_000, model.parts.size(), model.vertexCount, model.triangleCount,
					model.jointNames.length);
			LOG.info(text);
			say(client, text);
			return next;
		} catch (Exception e) {
			LOG.error("Body {} could not be loaded", which, e);
			say(client, "Body \"" + which + "\" could not be loaded: " + e.getMessage());
			return null;
		}
	}

	private static void say(Minecraft client, String text) {
		if (client.player != null) client.player.sendSystemMessage(Component.literal(text));
	}

	// --- Launcher L2c follow-up (owner, November 24): the body follows the traveller picked in the launcher, no /dragonborn ---

	private static volatile String traveller = "";
	private static boolean autoOn;
	private static boolean failed;

	/**
	 * Who travels, from the launcher ("dragonborn" or "steve"; bridge message "traveller", or a trip's "character"). Any
	 * thread. For the Dragonborn his body is loaded at once, even at the title screen, so it is ready before a world opens.
	 */
	public static void setTraveller(String character) {
		String next = character == null ? "" : character;
		if (next.equals(traveller)) return;
		traveller = next;
		LOG.info("Traveller from the launcher: {}", next.isEmpty() ? "none" : next);
		Minecraft client = Minecraft.getInstance();
		client.execute(() -> {
			failed = false;
			if (travellerIsDragonborn()) load(client, "dragonborn");
		});
	}

	public static boolean travellerIsDragonborn() {
		return "dragonborn".equals(traveller);
	}

	/** True once Minecraft's player wears the body the traveller needs (ReadySignal waits for it). */
	public static boolean bodyReady() {
		return !travellerIsDragonborn() || failed || (on && "dragonborn".equals(shown) && renderer != null);
	}

	/**
	 * Every client tick: with the Dragonborn as the traveller, Minecraft's player wears his body from the moment a world
	 * opens (before ReadySignal says ready, so a loading screen never ends on Steve); with Steve, a body switched on here
	 * is switched off again. A body that failed to load is not retried until the traveller is set again.
	 */
	public static void endTick(Minecraft client) {
		if (client.player == null || failed) return;
		boolean wearing = on && "dragonborn".equals(shown);
		if (travellerIsDragonborn() && !wearing) {
			toggle(client, "dragonborn");
			autoOn = on;
			failed = !on;
		} else if (!travellerIsDragonborn() && autoOn && wearing) {
			toggle(client, "dragonborn");
			autoOn = false;
		}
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
		AvatarLink.setWantPose(true);  // repeated each frame: the link may have connected (or Skyrim restarted) since
		Matrix4f[] bones = currentPose(client);
		if (switchToLive(client)) bones = currentPose(client);
		// While he visits, his body faces Skyrim's heading directly, not Minecraft's body turn: Minecraft swings the body after the
		// head (our camera direction) when they are over about 50 degrees apart, and each frame we turned it back, so with the
		// camera to his front side he shook even standing still (owner's test of 0.68; none from behind).
		float bodyYaw = DragonbornControls.visitBodyYaw(state.bodyRot);
		renderer.submit(poseStack, collector, bodyYaw, bones, state.lightCoords, overlay);
		drawNanos += System.nanoTime() - start;
		draws++;
		long now = System.currentTimeMillis();
		if (now - lastReport > 10_000) {
			LOG.info("Dragonborn drawn {} times in 10 s, {} microseconds each (skinning and submitting); pose: {}",
					draws, draws == 0 ? 0 : drawNanos / draws / 1000,
					poseFrames == 0 ? "rest pose (no new pose from Skyrim)" : poseFrames + " new poses from Skyrim");
			drawNanos = 0;
			draws = 0;
			poseFrames = 0;
			lastReport = now;
		}
		return true;
	}

	// --- Step 5d-3: his pose from Skyrim (protocol/avatar-link.md section 6) ---

	private static final AvatarLink.PoseFrame pose = new AvatarLink.PoseFrame();
	private static int mappedVersion = -1;
	private static int[] jointToBone = new int[0];  // per model joint: its index in the stream, or -1
	private static Matrix4f[] posed = new Matrix4f[0];
	private static int lastFrame = -1;
	private static int poseFrames;
	private static boolean announced;

	// --- Step 5d-6a: his real look, exported live by Skyrim (protocol/avatar-link.md section 2) ---

	private static String livePath = "";
	private static boolean liveAnnounced;

	/**
	 * When Skyrim's pose names a new appearance file (written when his look changes: race, face, hair, armour, weapons),
	 * loads it in place of the importer's sampled body. Returns true when the body changed, so the pose is matched again.
	 * A file that cannot be loaded is not retried until Skyrim writes the next one.
	 */
	private static boolean switchToLive(Minecraft client) {
		if (!"dragonborn".equals(shown) || testPose != null) return false;
		String path = pose.appearancePath;
		// Read in the background (6d-2 polish: 305 ms on the render thread froze our window whenever his look changed, and
		// Skyrim let go of his held keys and mouse buttons); only the texture upload happens here. A newer file waits until
		// the one being read is done.
		if (reading != null) {
			if (!reading.isDone()) return false;
			var done = reading;
			reading = null;
			return finishLive(client, done);
		}
		if (path == null || path.isEmpty() || path.equals(livePath)) return false;
		livePath = path;
		readStart = System.nanoTime();
		readRevision = pose.appearanceRevision;
		readPath = path;
		reading = java.util.concurrent.CompletableFuture.supplyAsync(() -> {
			try {
				return DragonbornModel.read(Path.of(path), "dragonborn-live");
			} catch (java.io.IOException e) {
				throw new java.io.UncheckedIOException(e);
			}
		}, net.minecraft.util.Util.backgroundExecutor());
		return false;
	}

	private static java.util.concurrent.CompletableFuture<DragonbornModel.Read> reading;
	private static long readStart;
	private static int readRevision;
	private static String readPath = "";

	private static boolean finishLive(Minecraft client, java.util.concurrent.CompletableFuture<DragonbornModel.Read> done) {
		String path = readPath;
		try {
			long start = readStart;
			long uploadStart = System.nanoTime();
			DragonbornModel model = done.join().upload();
			renderer = new DragonbornRenderer(model);
			long uploadMs = (System.nanoTime() - uploadStart) / 1_000_000;
			loaded.put("dragonborn", renderer);
			mappedVersion = -1;  // match the pose's bones to the new file's joints
			lastFrame = -1;
			String text = String.format("His look from Skyrim (revision %d) loaded in %d ms (%d ms of it on the render thread): %d parts, %d vertices, %d triangles, %d bones.",
					readRevision, (System.nanoTime() - start) / 1_000_000, uploadMs, model.parts.size(), model.vertexCount,
					model.triangleCount, model.jointNames.length);
			LOG.info("{} File: {}", text, path);
			if (!liveAnnounced) say(client, text);
			liveAnnounced = true;
			return true;
		} catch (Exception e) {
			LOG.error("His look from Skyrim could not be loaded: {}", path, e);
			say(client, "His look from Skyrim could not be loaded: " + e.getMessage());
			return false;
		}
	}

	/**
	 * Self-check of the axis and rotation maths on the first pose: the typical turn of each bone away from the rest pose
	 * (small when standing, tens of degrees at most; mirrored or transposed maths give far more) and the head's height.
	 */
	private static String selfCheck(DragonbornModel model) {
		List<Float> angles = new ArrayList<>();
		float headY = Float.NaN;
		Quaternionf rest = new Quaternionf();
		for (int j = 0; j < jointToBone.length; j++) {
			int o = jointToBone[j] * 8;
			if (o < 0) continue;
			float[] b = pose.bones;
			Quaternionf streamed = new Quaternionf(b[o + 3], b[o + 4], b[o + 5], b[o + 6]);
			model.restWorld[j].getNormalizedRotation(rest);
			angles.add((float) Math.toDegrees(streamed.difference(rest, new Quaternionf()).angle()));
			if (model.jointNames[j].startsWith("NPC Head")) headY = b[o + 1];
		}
		if (angles.isEmpty()) return "";
		angles.sort(null);
		return String.format("Check: median bone turn from the rest pose %.0f degrees (expected well under 45), head at %.2f blocks (expected about 1.7).",
				angles.get(angles.size() / 2), headY);
	}

	// --- TEST ONLY: hooks for the automated client game tests (src/gametest; scripts\check-all.ps1) ---

	/** A pose to use instead of Skyrim's (null: Skyrim's). Raise its frame number to apply a change. */
	public static AvatarLink.@org.jspecify.annotations.Nullable PoseFrame testPose;

	/** Shows the given body ("dragonborn" or "steve"), as the chat command would. */
	public static void testShow(String which) {
		if (!(on && which.equals(shown))) toggle(Minecraft.getInstance(), which);
	}

	private static final Map<String, Path> testFiles = new HashMap<>();

	/** Shows any appearance file under a name (lower case, digits and dashes), for example the live exporter's newest. */
	public static void testShowFile(String name, Path glb) {
		testFiles.put(name, glb);
		loaded.remove(name);
		testShow(name);
	}

	/** Back to the normal player body. */
	public static void testHide() {
		if (on) toggle(Minecraft.getInstance(), shown);
	}

	/** The body being shown, or null. */
	public static @org.jspecify.annotations.Nullable DragonbornModel testModel() {
		return on && renderer != null ? renderer.model() : null;
	}

	private static boolean readPose() {
		AvatarLink.PoseFrame source = testPose;
		if (source == null) return AvatarLink.readPose(pose);
		pose.skeletonVersion = source.skeletonVersion;
		pose.boneCount = source.boneCount;
		pose.frame = source.frame;
		pose.names = source.names;
		pose.appearanceRevision = source.appearanceRevision;
		pose.appearancePath = source.appearancePath;
		System.arraycopy(source.bones, 0, pose.bones, 0, source.boneCount * 8);
		return true;
	}

	/** Each joint's matrix in model space: from Skyrim's newest pose where it sends that bone, else the rest pose. */
	private static Matrix4f[] currentPose(Minecraft client) {
		DragonbornModel model = renderer.model();
		if (!readPose() || pose.boneCount == 0) return mappedVersion < 0 ? renderer.rest() : posed;
		if (pose.skeletonVersion != mappedVersion) {
			Map<String, Integer> byName = new HashMap<>();
			for (int i = 0; i < pose.boneCount; i++) byName.put(pose.names[i], i);
			jointToBone = new int[model.jointNames.length];
			posed = new Matrix4f[model.jointNames.length];
			int matched = 0;
			for (int j = 0; j < jointToBone.length; j++) {
				jointToBone[j] = byName.getOrDefault(model.jointNames[j], -1);
				posed[j] = new Matrix4f(model.restWorld[j]);
				if (jointToBone[j] >= 0) matched++;
			}
			mappedVersion = pose.skeletonVersion;
			if (!announced) {  // once: which body bones Skyrim's live skeleton lacks (they follow their parents instead)
				List<String> missing = new ArrayList<>();
				for (int j = 0; j < jointToBone.length; j++) if (jointToBone[j] < 0) missing.add(model.jointNames[j]);
				LOG.info("Dragonborn pose: body bones not in Skyrim's pose ({}): {}", missing.size(), missing);
				LOG.info("Dragonborn pose: bones Skyrim sends ({}): {}", pose.boneCount, java.util.Arrays.asList(pose.names));
			}
			String text = String.format("Dragonborn pose from Skyrim: %d bones received, %d of the body's %d bones matched. %s",
					pose.boneCount, matched, jointToBone.length, selfCheck(model));
			LOG.info(text);
			if (!announced) say(client, text);
			announced = true;
		}
		if (pose.frame != lastFrame) {
			lastFrame = pose.frame;
			poseFrames++;
			float[] b = pose.bones;
			for (int j = 0; j < jointToBone.length; j++) {
				int i = jointToBone[j];
				if (i < 0) continue;
				int o = i * 8;
				posed[j].translationRotateScale(b[o], b[o + 1], b[o + 2], b[o + 3], b[o + 4], b[o + 5], b[o + 6], b[o + 7]);
			}
			// Joints the pose does not include follow their nearest parent joint, keeping their rest offset from it
			// (protocol/avatar-link.md section 6), so fingers move with the hand (owner's test: they stayed behind).
			for (int j : model.parentsFirst) {
				if (jointToBone[j] >= 0) continue;
				int p = model.parentJoint[j];
				if (p < 0) posed[j].set(model.restWorld[j]);
				else posed[p].mul(model.restFromParent[j], posed[j]);
			}
		}
		return posed;
	}
}
