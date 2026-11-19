package readyplayer2.minecraft.gametest;

import net.fabricmc.fabric.api.client.gametest.v1.FabricClientGameTest;
import net.fabricmc.fabric.api.client.gametest.v1.context.ClientGameTestContext;
import net.fabricmc.fabric.api.client.gametest.v1.context.TestSingleplayerContext;
import net.minecraft.client.CameraType;
import org.joml.Matrix4f;
import org.joml.Quaternionf;
import org.joml.Vector3f;
import readyplayer2.minecraft.client.avatar.AvatarExporter;
import readyplayer2.minecraft.client.avatar.AvatarLink;
import readyplayer2.minecraft.client.avatar.StevePoseSender;
import readyplayer2.minecraft.client.dragonborn.DragonbornMode;
import readyplayer2.minecraft.client.dragonborn.DragonbornModel;
import readyplayer2.minecraft.client.dragonborn.TerrainSender;
import org.slf4j.LoggerFactory;

import java.nio.file.Path;
import java.util.ArrayList;
import java.util.List;
import java.util.Set;

/**
 * Automated Minecraft check (owner approved, November 16, 2026): draws the avatars in a fresh test world and saves
 * screenshots for Claude Code to look at before the owner tests. Run with {@code scripts\check-all.ps1 -GameTest}
 * (or {@code gradlew runClientGameTest}); screenshots land in {@code build\run\clientGameTest\screenshots}.
 *
 * <p>Pictures: 1 plain Steve; 2 the Dragonborn at rest; 3 the Dragonborn with a fake Skyrim pose that only has the bones
 * Skyrim's live skeleton really sends (no fingers or toes), right arm raised: hand and fingers must stay on the arm
 * (the stretching bug of November 16); 4 the sampled Steve drawn by the same drawer; 5 Steve dressed (trimmed and dyed
 * armour, sword, shield) as Minecraft draws him; 6 the same, drawn by the shared drawer from the live exporter's file.
 */
public class AvatarGameTest implements FabricClientGameTest {
	/** The bones Skyrim's live third-person skeleton sends (plugin 0.18 log, November 16, 2026), minus the non-body nodes. */
	private static final Set<String> SKYRIM_LIVE_BONES = Set.of(
			"NPC Root [Root]", "NPC COM [COM ]", "NPC Pelvis [Pelv]", "NPC L Thigh [LThg]", "NPC L Calf [LClf]", "NPC L Foot [Lft ]",
			"NPC R Thigh [RThg]", "NPC R Calf [RClf]", "NPC R Foot [Rft ]", "NPC Spine [Spn0]", "NPC Spine1 [Spn1]", "NPC Spine2 [Spn2]",
			"NPC Neck [Neck]", "NPC Head [Head]", "NPC R Clavicle [RClv]", "NPC R UpperArm [RUar]", "NPC R Forearm [RLar]",
			"NPC R Hand [RHnd]", "NPC R UpperarmTwist1 [RUt1]", "NPC R UpperarmTwist2 [RUt2]", "NPC L Clavicle [LClv]",
			"NPC L UpperArm [LUar]", "NPC L Forearm [LLar]", "NPC L Hand [LHnd]", "NPC L UpperarmTwist1 [LUt1]",
			"NPC L UpperarmTwist2 [LUt2]");

	@Override
	public void runTest(ClientGameTestContext context) {
		try (TestSingleplayerContext world = context.worldBuilder().create()) {
			world.getConnection().waitForChunksRender();
			context.runOnClient(client -> {
				client.options.setCameraType(CameraType.THIRD_PERSON_FRONT);
				if (!client.gui.hud.isHidden()) client.gui.hud.toggle();  // like F1: no chat or hotbar over the body
			});
			context.waitTicks(20);
			context.takeScreenshot("rp2-1-steve-vanilla");

			context.runOnClient(client -> DragonbornMode.testShow("dragonborn"));
			context.waitTicks(10);
			context.takeScreenshot("rp2-2-dragonborn-rest");

			context.runOnClient(client -> DragonbornMode.testPose = raisedArmPose(DragonbornMode.testModel()));
			context.waitTicks(10);
			context.takeScreenshot("rp2-3-dragonborn-skyrim-bones-arm-raised");
			DragonbornMode.testPose = null;

			context.runOnClient(client -> DragonbornMode.testShow("steve"));
			context.waitTicks(10);
			context.takeScreenshot("rp2-4-sampled-steve");

			context.runOnClient(client -> DragonbornMode.testHide());

			// Step 5d-5b, Minecraft's live exporter: dressed as Minecraft draws him (trimmed chestplate, dyed leggings,
			// sword, shield), then drawn by the shared drawer from the exported file in the exported pose. Both
			// pictures must match; the file is also checked as glTF by check-all.ps1.
			var server = world.getServer();
			server.runCommand("item replace entity @a armor.head with minecraft:diamond_helmet");
			server.runCommand("item replace entity @a armor.chest with minecraft:iron_chestplate[minecraft:trim={pattern:\"minecraft:coast\",material:\"minecraft:gold\"}]");
			server.runCommand("item replace entity @a armor.legs with minecraft:leather_leggings[minecraft:dyed_color=16711680]");
			server.runCommand("item replace entity @a armor.feet with minecraft:golden_boots");
			server.runCommand("item replace entity @a weapon.mainhand with minecraft:diamond_sword");
			server.runCommand("item replace entity @a weapon.offhand with minecraft:shield");
			context.waitTicks(20);
			context.takeScreenshot("rp2-5-dressed-vanilla");

			// One capture a tick, as Skyrim's link would ask every frame: the look must stay the same for two captures, and
			// the trim texture is copied back from the graphics card first.
			for (int i = 0; i < 100 && context.computeOnClient(client -> StevePoseSender.testLiveAppearance()) == null; i++) {
				context.runOnClient(AvatarExporter::testCaptureLook);
				context.waitTicks(1);
			}
			context.waitFor(client -> StevePoseSender.testLiveAppearance() != null, 200);
			context.runOnClient(client -> {
				DragonbornMode.testPose = StevePoseSender.testLastPose();
				DragonbornMode.testShowFile("live-steve", Path.of(StevePoseSender.testLiveAppearance()));
			});
			context.waitTicks(10);
			context.takeScreenshot("rp2-6-dressed-live-export");
			DragonbornMode.testPose = null;
			context.runOnClient(client -> DragonbornMode.testHide());

			// Step 5d-7a, terrain for the Dragonborn: a slab, a fence and a 3 x 3 x 2 stone block next to the player; the
			// merged boxes must cover exactly the full blocks, and the slab and fence must keep their own shapes.
			server.runCommand("execute at @p run fill ~3 ~ ~3 ~5 ~1 ~5 minecraft:stone");
			server.runCommand("execute at @p run setblock ~-3 ~ ~-3 minecraft:stone_slab");
			server.runCommand("execute at @p run setblock ~-3 ~ ~3 minecraft:oak_fence");
			// Step 5d-8b: a glass tank holding 2 x 2 x 2 still water (x +7 to +8, z -1 to 0): one water box, its surface 8/9 of
			// a block above the second layer (glass above it).
			server.runCommand("execute at @p run fill ~6 ~-1 ~-2 ~9 ~2 ~1 minecraft:glass hollow");
			server.runCommand("execute at @p run fill ~7 ~ ~-1 ~8 ~1 ~0 minecraft:water");
			context.waitTicks(10);
			String terrain = context.computeOnClient(client -> TerrainSender.testCheck(client.level, client.player.blockPosition()));
			LoggerFactory.getLogger("ReadyPlayer2/GameTest").info("Terrain check: {}", terrain);
		}
	}

	/**
	 * A pose like Skyrim's: only {@link #SKYRIM_LIVE_BONES}, in model space, the right upper arm turned forward and up
	 * by 80 degrees (the forearm and hand, which Skyrim does send, turn with it; the fingers, which it does not, must
	 * follow by the drawer's rule).
	 */
	private static AvatarLink.PoseFrame raisedArmPose(DragonbornModel model) {
		if (model == null) throw new IllegalStateException("the Dragonborn's body is not shown");
		int n = model.jointNames.length;
		Matrix4f[] world = new Matrix4f[n];
		String arm = "NPC R UpperArm [RUar]";
		for (int j : model.parentsFirst) {
			int p = model.parentJoint[j];
			if (model.jointNames[j].equals(arm)) {
				Matrix4f rest = model.restWorld[j];
				Vector3f pivot = rest.getTranslation(new Vector3f());
				// Turn about the shoulder, around the model's X axis (forward and up).
				world[j] = new Matrix4f().translation(pivot).rotateX((float) Math.toRadians(-80)).translate(pivot.negate(new Vector3f())).mul(rest);
			} else if (p >= 0 && world[p] != null) {
				world[j] = new Matrix4f(world[p]).mul(model.restFromParent[j]);
			} else {
				world[j] = new Matrix4f(model.restWorld[j]);
			}
		}
		List<String> names = new ArrayList<>();
		List<Matrix4f> bones = new ArrayList<>();
		for (int j = 0; j < n; j++) {
			if (SKYRIM_LIVE_BONES.contains(model.jointNames[j])) {
				names.add(model.jointNames[j]);
				bones.add(world[j]);
			}
		}
		AvatarLink.PoseFrame frame = new AvatarLink.PoseFrame();
		frame.skeletonVersion = 9001;
		frame.boneCount = names.size();
		frame.frame = 1;
		frame.names = names.toArray(String[]::new);
		Vector3f t = new Vector3f();
		Quaternionf q = new Quaternionf();
		for (int i = 0; i < names.size(); i++) {
			bones.get(i).getTranslation(t);
			bones.get(i).getNormalizedRotation(q);
			int o = i * 8;
			frame.bones[o] = t.x; frame.bones[o + 1] = t.y; frame.bones[o + 2] = t.z;
			frame.bones[o + 3] = q.x; frame.bones[o + 4] = q.y; frame.bones[o + 5] = q.z; frame.bones[o + 6] = q.w;
			frame.bones[o + 7] = 1f;
		}
		return frame;
	}
}
