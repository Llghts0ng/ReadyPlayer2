package readyplayer2.minecraft.client.avatar;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import net.minecraft.client.Minecraft;
import net.minecraft.core.component.DataComponents;
import net.minecraft.world.InteractionHand;
import net.minecraft.world.item.ItemStack;
import net.minecraft.world.item.component.SwingAnimation;
import net.minecraft.util.Mth;
import readyplayer2.minecraft.ReadyPlayer2;
import readyplayer2.minecraft.client.visit.SteveVisit;

/**
 * Steps 5b, 5c and 5d-5: every frame, while Skyrim shows Steve, capture him exactly as Minecraft poses and animates
 * him (skin, armor, held items): his pose and appearance file go to Skyrim by the shared method (StevePoseSender,
 * SteveExporter), and in first person his arm and held item go as triangles (geometry streaming, adapted from
 * SkyCraft; master design 4.4 items 1a and 1b). Streaming of his body was removed in 5d-5c.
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
	private static final float MAX_HEAD_TURN = 50.0F;  // vanilla LivingEntity.getMaxHeadRotationRelativeToBody

	private static SkyAtlas atlas;
	private static long frames;
	private static long nextReport;
	private static boolean drivenBySkyrim;
	private static float walkPos, walkPosOld, walkSpeed;
	private static float bodyYaw, bodyYawOld;
	private static int lastAttackCount;
	private static float swimAmount, swimAmountOld;
	private static int atlasSentTo;  // the Skyrim process that has our atlas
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

	/** His body heading this frame (degrees clockwise from Skyrim north), between the last two ticks. */
	static float bodyYaw() {
		return bodyYawOld + Mth.wrapDegrees(bodyYaw - bodyYawOld) * (float) tickCarry;
	}

	/** The head's turn relative to the body (Minecraft's "net head yaw"), at most 50 degrees either way. */
	static float netHeadYaw() {
		return Mth.clamp(Mth.wrapDegrees(AvatarLink.lookYaw() - bodyYaw()), -MAX_HEAD_TURN, MAX_HEAD_TURN);
	}

	/** Swimming in Skyrim and moving: Minecraft's swim pose (standing still in water he treads water upright). */
	static boolean swimming() {
		return AvatarLink.skyrimSwimming() && AvatarLink.skyrimSpeed() > 10.0F;
	}

	static float swimAmount() {
		return swimAmountOld + (swimAmount - swimAmountOld) * (float) tickCarry;
	}

	static float headPitch() {
		return Mth.clamp(AvatarLink.lookPitch(), -90.0F, 90.0F);
	}

	/**
	 * Minecraft's own rules, run at 20 ticks a second from what Skyrim reports (owner's test 4: in Minecraft the
	 * head follows the mouse first and the body only turns once the head has turned far enough).
	 * Walk (vanilla WalkAnimationState): the target is 4 x blocks moved per tick, at most 1; the swing speed closes
	 * 40% of the gap to it; the swing position advances by the speed.
	 * Body turn (vanilla LivingEntity.tick and tickHeadTurn): while moving faster than 0.05 blocks a tick the body
	 * aims along the movement, or opposite it when walking backwards (more than 95 degrees from where he looks);
	 * standing still it aims where it already points. It closes 30% of the gap each tick, and is dragged along
	 * whenever the head would be more than 50 degrees off it.
	 */
	private static void advance() {
		long now = System.nanoTime();
		double seconds = lastNanos == 0 ? 0 : Math.min(0.25, (now - lastNanos) / 1e9);
		lastNanos = now;
		float blocksPerTick = AvatarLink.skyrimSpeed() / UNITS_PER_BLOCK / 20.0F;
		float target = Math.min(blocksPerTick * 4.0F, 1.0F);
		float look = AvatarLink.lookYaw();
		tickCarry += seconds * 20.0;
		while (tickCarry >= 1.0) {
			tickCarry -= 1.0;
			walkPosOld = walkPos;
			walkSpeed += (target - walkSpeed) * 0.4F;
			walkPos += walkSpeed;
			// Swimming (vanilla Player.updateSwimAmount): eases 9% of the way a tick, in or out of the swim pose.
			swimAmountOld = swimAmount;
			swimAmount = swimming() ? Math.min(1.0F, swimAmount + 0.09F) : Math.max(0.0F, swimAmount - 0.09F);

			bodyYawOld = bodyYaw;
			float bodyTarget = bodyYaw;
			if (blocksPerTick > 0.05F) {
				float move = AvatarLink.moveYaw();
				bodyTarget = Math.abs(Mth.wrapDegrees(look - move)) > 95.0F ? move + 180.0F : move;
			}
			bodyYaw += Mth.wrapDegrees(bodyTarget - bodyYaw) * 0.3F;
			float head = Mth.wrapDegrees(look - bodyYaw);
			if (Math.abs(head) > MAX_HEAD_TURN) bodyYaw += head - Math.signum(head) * MAX_HEAD_TURN;
			bodyYaw = Mth.wrapDegrees(bodyYaw);
		}
	}

	public static void frame(Minecraft minecraft) {
		AvatarLink.poll();
		// Only while Skyrim shows Steve (owner's test 1: Steve only needs sending while he is in Skyrim).
		if (minecraft.player == null || minecraft.level == null || !AvatarLink.wanted()) {
			lastNanos = 0;
			AvatarLink.setBodyYaw(0.0F, false);
			return;
		}
		// Skyrim says whether it is the front window (Minecraft's own focus is faked while Skyrim drives it, step 5e-1).
		// Step 5e-4: once Minecraft's own movement moves him (SteveVisit), his walk, crouch, head and body are Minecraft's
		// own, as in Minecraft; Skyrim only turns the model to his body heading.
		boolean front = AvatarLink.skyrimFront();
		boolean minecraftMoves = front && SteveVisit.moving();
		drivenBySkyrim = front && !minecraftMoves;
		if (!drivenBySkyrim) bodyYaw = bodyYawOld = AvatarLink.lookYaw();  // start facing the camera when Skyrim takes over
		advance();
		if (minecraftMoves) {
			float partial = minecraft.getDeltaTracker().getGameTimeDeltaPartialTick(false);
			AvatarLink.setBodyYaw(Mth.wrapDegrees(Mth.rotLerp(partial, minecraft.player.yBodyRotO, minecraft.player.yBodyRot) - 180.0F), true);
		} else {
			AvatarLink.setBodyYaw(bodyYaw(), drivenBySkyrim);
		}
		// Each swing Skyrim starts swings his arm exactly as Minecraft's attack key does (its own swing, with the held
		// item's attack animation), so the swing's length and look follow Minecraft's rules. Counted, not a yes/no
		// flag: quick attacks run into each other in Skyrim (owner's test 6: only the first one swung).
		int attacks = AvatarLink.attackCount();
		if (front && attacks != lastAttackCount) {
			ItemStack held = minecraft.player.getMainHandItem();
			minecraft.player.swing(InteractionHand.MAIN_HAND, held.getOrDefault(DataComponents.ATTACK_ANIMATION, SwingAnimation.DEFAULT), false);
		}
		lastAttackCount = attacks;
		if (atlas == null || atlas.stale(minecraft)) {
			atlas = SkyAtlas.build(minecraft);
			atlasSentTo = 0;
		}
		// The block and item atlas (items held in first person) goes once to each Skyrim; it is large, so it waits for ring space.
		if (atlasSentTo != AvatarLink.skyrimPid()) {
			ByteBuffer header = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putInt(atlas.width).putInt(atlas.height).flip();
			boolean ok = AvatarLink.writeRender(AvatarProto.REN_ATLAS, header, atlas.pixels.duplicate().clear());
			ReadyPlayer2.LOGGER.info("Avatar link: sent the {}x{} block and item atlas to Skyrim ({})", atlas.width, atlas.height, ok ? "ok" : "FAILED");
			atlasSentTo = AvatarLink.skyrimPid();  // once either way: a failure is logged, not retried every frame
		}
		AvatarExporter.frame(minecraft, atlas, minecraft.getDeltaTracker().getGameTimeDeltaPartialTick(false), front && AvatarLink.skyrimFirstPerson());
		frames++;
		long now = System.currentTimeMillis();
		if (now >= nextReport) {
			if (nextReport != 0) {
				ReadyPlayer2.LOGGER.info("Avatar link: captured Steve {} times in the last 10 seconds ({}; Skyrim speed {} units/s)", frames,
					drivenBySkyrim ? "moved by Skyrim" : "moved by Minecraft", Math.round(AvatarLink.skyrimSpeed()));
			}
			frames = 0;
			nextReport = now + 10_000;
		}
	}
}
