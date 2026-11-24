package readyplayer2.minecraft.client.dragonborn;

import net.minecraft.client.CameraType;
import net.minecraft.client.Minecraft;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.util.Mth;
import net.minecraft.world.phys.Vec3;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import readyplayer2.minecraft.client.avatar.AvatarLink;

import static readyplayer2.minecraft.client.avatar.AvatarProto.DV_DEAD;
import static readyplayer2.minecraft.client.avatar.AvatarProto.DV_FIRST_PERSON;
import static readyplayer2.minecraft.client.avatar.AvatarProto.DV_MENU;
import static readyplayer2.minecraft.client.avatar.AvatarProto.DV_STANDING;

/**
 * Step 5d-7b2: the Dragonborn visiting Minecraft is played from Minecraft's window. Controls follow the character (master
 * design principle 20, DECIDED): his keys are Skyrim's, from Skyrim's own key settings. Skyrim says which keys it takes
 * ({@link AvatarLink.DragonVisit#skyrimTakes}; since step 6c-2 every key); while our window is in front and no Minecraft screen
 * is open, those keys, the mouse buttons, the wheel and the mouse movement go to Skyrim instead of to Minecraft
 * (KeyboardHandlerMixin, MouseTurnMixin), and Skyrim plays them into its own input (adapters/skyrim/src/DragonbornControls.cpp),
 * so they also open and work his Skyrim menus, drawn over our window (SkyrimInterface). Only Minecraft's chat and command keys
 * stay Minecraft's, for tests, while no Skyrim menu is open (DV_MENU).
 *
 * Our camera follows Skyrim's camera every frame (it can turn round him in third person while he stands), and his body
 * Skyrim's heading. Skyrim's Toggle POV key switches our camera between first and third person.
 */
public final class DragonbornControls {
	private static final Logger LOG = LoggerFactory.getLogger("ReadyPlayer2/DragonbornControls");
	private static final boolean[] HELD = new boolean[512];  // keys (SDL scancodes) we are holding down for Skyrim
	private static AvatarLink.DragonVisit visit;  // Skyrim's latest, while he visits
	private static boolean driving;
	private static int buttons;  // step 6c-2: mouse buttons we are holding down for Skyrim (bit per button)
	private static int wheel, clicks;  // step 6c-2: wheel notches sent (running total), clicks for the log
	private static double wheelRemainder;
	private static int frame;
	private static double mouseX, mouseY;  // running totals for Skyrim
	private static int lastViewFlag = -1;
	private static int presses;
	private static double moved;
	private static long lastReport;

	private DragonbornControls() {}

	/** Just before Minecraft draws a frame: who drives, what Skyrim gets, and where our camera looks. */
	public static void beforeRender(Minecraft minecraft) {
		LocalPlayer player = minecraft.player;
		AvatarLink.DragonVisit v = player == null ? null : AvatarLink.readDragonVisit();
		visit = v != null && v.active() ? v : null;
		boolean want = visit != null && minecraft.isWindowActive() && minecraft.gui.screen() == null && minecraft.mouseHandler.isMouseGrabbed();
		if (want != driving) {
			driving = want;
			if (!want) {
				java.util.Arrays.fill(HELD, false);  // Skyrim lets go of everything
				buttons = 0;
			}
			LOG.info(want ? "Dragonborn controls: our window drives him (Skyrim's movement keys and the mouse go to Skyrim)"
				: "Dragonborn controls: our window no longer drives him");
		}
		if (AvatarLink.active() && (visit != null || frame != 0)) {
			int[] bits = new int[16];
			for (int sc = 1; sc < HELD.length; sc++) if (HELD[sc]) bits[sc >>> 5] |= 1 << (sc & 31);
			AvatarLink.writeDragonDrive(driving, ++frame, (long) Math.floor(mouseX), (long) Math.floor(mouseY), bits, buttons, wheel);
		}
		if (visit == null) {
			lastViewFlag = -1;
			shown = VisitSmoothing.smooth(null);
			return;
		}
		if ((visit.flags() & DV_DEAD) != 0) return;  // step 6d-3: our death and respawn run; he is not followed meanwhile
		// His place and Skyrim's camera place blended between Skyrim's last two frames (VisitSmoothing), so a fast fall is smooth.
		shown = VisitSmoothing.smooth(visit);
		follow(minecraft, player, shown);
		report();
	}

	private static void follow(Minecraft minecraft, LocalPlayer player, AvatarLink.DragonVisit v) {
		// Where Skyrim has him now, every frame, and as last tick's place too, so the camera and his body (drawn between the
		// two) show exactly that (owner's test of 0.36: from our window he stuttered, smooth in Skyrim's; our 20 ticks a second
		// caught Skyrim's 60 frames unevenly). DragonbornVisit still moves him once a tick for Minecraft's own logic.
		measure(player, v);
		player.setPos(v.x(), v.y(), v.z());
		lastSetX = v.x();
		lastSetY = v.y();
		lastSetZ = v.z();
		player.xo = v.x();
		player.yo = v.y();
		player.zo = v.z();
		// Turn the shortest way (Skyrim's headings can pass 360 degrees), and set last frame's values too, so nothing lags.
		float yaw = player.getYRot() + Mth.wrapDegrees(v.camYaw() - player.getYRot());
		float pitch = Mth.clamp(v.camPitch(), -90.0F, 90.0F);
		player.setYRot(yaw);
		player.yRotO = yaw;
		player.setXRot(pitch);
		player.xRotO = pitch;
		player.setYHeadRot(yaw);
		player.yHeadRotO = yaw;
		float body = player.yBodyRot + Mth.wrapDegrees(v.yaw() - player.yBodyRot);
		player.setYBodyRot(body);
		player.yBodyRotO = body;
		// Skyrim's Toggle POV switches our camera (only when it changes, so Minecraft's own view key still works too).
		int viewFlag = v.flags() & DV_FIRST_PERSON;
		if (viewFlag != lastViewFlag) {
			if (lastViewFlag >= 0) minecraft.options.setCameraType(viewFlag != 0 ? CameraType.FIRST_PERSON : CameraType.THIRD_PERSON_BACK);
			lastViewFlag = viewFlag;
		}
	}

	/** A key in our window (KeyboardHandlerMixin). True: it is Skyrim's, Minecraft does not see it. */
	public static boolean onKey(int action, int scancode) {
		if (scancode <= 0 || scancode >= HELD.length) return false;
		if (action == 0) {  // released: whoever got the press gets the release
			if (!HELD[scancode]) return false;
			HELD[scancode] = false;
			return true;
		}
		if (HELD[scancode]) return true;  // repeats of a key Skyrim holds
		if (action == 1 && driving && visit != null && visit.skyrimTakes(scancode) && !keptForTests(scancode)) {
			HELD[scancode] = true;
			presses++;
			return true;
		}
		return false;
	}

	/** Step 6c-2: Minecraft's chat and command keys stay Minecraft's (tests) while no Skyrim menu is open. */
	private static boolean keptForTests(int scancode) {
		if (visit == null || (visit.flags() & DV_MENU) != 0) return false;
		Minecraft minecraft = Minecraft.getInstance();
		return scancode == keyboardCode(minecraft.options.keyChat) || scancode == keyboardCode(minecraft.options.keyCommand);
	}

	private static int keyboardCode(net.minecraft.client.KeyMapping mapping) {
		com.mojang.blaze3d.platform.InputConstants.Key key = ((readyplayer2.minecraft.client.mixin.KeyMappingAccessor) mapping).readyplayer2$key();
		return key.getType() == com.mojang.blaze3d.platform.InputConstants.Type.KEYBOARD ? key.getValue() : 0;
	}

	/** Step 6c-2: a mouse button in our window (MouseTurnMixin). True: it is Skyrim's, Minecraft does not see it. */
	public static boolean onMouseButton(int sdlButton, int action) {
		// Minecraft 26.3 numbers buttons as SDL does (1 left, 2 middle, 3 right, 4 and 5 side buttons); Skyrim as DirectInput
		// (0 left, 1 right, 2 middle, 3 and up side buttons). Owner's test of 0.72: untranslated, left click blocked.
		int button = switch (sdlButton) {
			case 1 -> 0;
			case 2 -> 2;
			case 3 -> 1;
			default -> sdlButton - 1;
		};
		if (button < 0 || button > 7) return false;
		int bit = 1 << button;
		if (action == 0) {  // released: whoever got the press gets the release
			if ((buttons & bit) == 0) return false;
			buttons &= ~bit;
			return true;
		}
		if (action == 1 && driving && visit != null) {
			buttons |= bit;
			clicks++;
			return true;
		}
		return false;
	}

	/** Step 6c-2: the mouse wheel in our window (MouseTurnMixin). True: it is Skyrim's (whole notches; fine wheels add up). */
	public static boolean onScroll(double yOffset) {
		if (!driving || visit == null) return false;
		wheelRemainder += yOffset;
		int notches = (int) wheelRemainder;  // towards zero
		wheelRemainder -= notches;
		wheel += notches;
		return true;
	}

	/** Skyrim's latest visit while he visits (this frame's), else null. */
	public static AvatarLink.@org.jspecify.annotations.Nullable DragonVisit currentVisit() {
		return visit;
	}

	private static AvatarLink.@org.jspecify.annotations.Nullable DragonVisit shown;

	/** The visit as shown this frame: places blended between Skyrim's last two frames (VisitSmoothing); null when none. */
	public static AvatarLink.@org.jspecify.annotations.Nullable DragonVisit shownVisit() {
		return visit == null ? null : shown;
	}

	/** His body's facing to draw: Skyrim's heading while he visits, else {@code fallback} (Minecraft's own body turn). */
	public static float visitBodyYaw(float fallback) {
		AvatarLink.DragonVisit v = visit;
		return v != null ? v.yaw() : fallback;
	}

	/** Minecraft is about to turn our player by the mouse (MouseTurnMixin). True: Skyrim turns him instead. */
	public static boolean onTurn(double dx, double dy) {
		if (visit == null) return false;
		if (driving) {
			mouseX += dx;
			mouseY += dy;
			moved += Math.abs(dx) + Math.abs(dy);
		}
		return true;  // while he visits, only Skyrim turns him
	}

	// Smoothness check (owner, November 19: from our window he still stutters when jumping up blocks or jumping far; smooth
	// otherwise). Per frame drawn, on the ground and in the air apart: did Skyrim's place repeat or skip frames, did anything
	// besides our own code move him between frames, and the largest height change between two frames in the air.
	private static double lastSetX = Double.NaN, lastSetY, lastSetZ;
	private static int lastVisitFrame;
	private static final int[] FRAMES = new int[6];  // ground: frames, repeats, skips; air: the same
	private static int foreign;
	private static double foreignMax, airStepMax;

	private static void measure(LocalPlayer player, AvatarLink.DragonVisit v) {
		int k = (v.flags() & DV_STANDING) == 0 ? 3 : 0;
		FRAMES[k]++;
		int skyrimFrames = v.frame() - lastVisitFrame;
		if (skyrimFrames == 0) FRAMES[k + 1]++;
		else if (skyrimFrames >= 2) FRAMES[k + 2]++;
		lastVisitFrame = v.frame();
		if (Double.isNaN(lastSetX)) return;
		Vec3 now = player.position(), tick = DragonbornVisit.lastTick();
		double sinceFrame = now.distanceTo(new Vec3(lastSetX, lastSetY, lastSetZ)), sinceTick = tick == null ? Double.MAX_VALUE : now.distanceTo(tick);
		if (sinceFrame > 0.01 && sinceTick > 0.01) {
			foreign++;
			foreignMax = Math.max(foreignMax, Math.min(sinceFrame, sinceTick));
		}
		if (k == 3) airStepMax = Math.max(airStepMax, Math.abs(v.y() - lastSetY));
	}

	private static void report() {
		long now = System.currentTimeMillis();
		if (!driving || now - lastReport < 5000) return;
		lastReport = now;
		int held = 0;
		for (boolean h : HELD) if (h) held++;
		LOG.info("Dragonborn controls, last 5 s: {} key presses, {} clicks and {} pixels of mouse movement sent to Skyrim (wheel total {}); {} keys held now; Skyrim menu open: {}",
			presses, clicks, String.format("%.0f", moved), wheel, held, visit != null && (visit.flags() & DV_MENU) != 0);
		LOG.info("Dragonborn smoothness, last 5 s: on the ground {} frames drawn ({} showed the same Skyrim frame again, {} skipped Skyrim frames), in the air {} ({} again, {} skipped); "
			+ "largest height change between two frames in the air {} blocks; moved by something besides our code {} times (largest {} blocks; expected 0)",
			FRAMES[0], FRAMES[1], FRAMES[2], FRAMES[3], FRAMES[4], FRAMES[5], String.format("%.3f", airStepMax), foreign, String.format("%.3f", foreignMax));
		java.util.Arrays.fill(FRAMES, 0);
		foreign = 0;
		foreignMax = airStepMax = 0;
		presses = 0;
		clicks = 0;
		moved = 0;
	}
}
