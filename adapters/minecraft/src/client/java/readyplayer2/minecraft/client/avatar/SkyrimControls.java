package readyplayer2.minecraft.client.avatar;

import com.mojang.blaze3d.platform.InputConstants;
import com.mojang.blaze3d.platform.Window;
import net.minecraft.client.CameraType;
import net.minecraft.client.KeyMapping;
import net.minecraft.client.Minecraft;
import readyplayer2.minecraft.ReadyPlayer2;
import readyplayer2.minecraft.client.mixin.KeyMappingAccessor;
import readyplayer2.minecraft.client.mixin.MouseHandlerAccessor;

/**
 * Step 5e-1, being Steve in Skyrim: while Skyrim shows Steve and is the front window, Skyrim drives Minecraft.
 * Keys and mouse pressed in Skyrim arrive here (SkyrimInput); Minecraft acts as if its own window had focus
 * (WindowFocusMixin), never touches the real mouse (InputConstantsMixin), draws no world (GameRendererMixin), runs
 * at full frame rate (FramerateLimitMixin), and its HUD and menus go to Skyrim every frame (OverlayExporter).
 * Its window is sized to Skyrim's picture meanwhile, so the HUD is drawn at Skyrim's resolution, and put back after.
 * The approach follows SkyCraft (MIT; third_party/skycraft.md).
 */
public final class SkyrimControls {
	private static boolean active;
	private static int savedWidth, savedHeight;
	private static boolean resized;
	private static int lastViewportW, lastViewportH;
	private static CameraType savedCamera;

	private SkyrimControls() {}

	/** True while Skyrim drives Minecraft's input and shows its HUD. */
	public static boolean active() {
		return active;
	}

	/** Start of each frame (Minecraft.runTick): switch on or off, then play Skyrim's input into Minecraft. */
	public static void beginFrame(Minecraft minecraft) {
		AvatarLink.poll();
		boolean want = minecraft.player != null && AvatarLink.wanted() && AvatarLink.skyrimFront();
		if (want != active) {
			if (want) start(minecraft);
			else stop(minecraft);
		}
		if (!active) {
			// Step 6d-2: while the Dragonborn visits, the ring carries his hits on our mobs.
			if (readyplayer2.minecraft.client.dragonborn.DragonbornControls.currentVisit() != null) readyplayer2.minecraft.client.dragonborn.MobSender.drainHits();
			else AvatarLink.skipInput();
			AvatarLink.setMcState(0, 0);
			return;
		}
		fitWindow(minecraft);
		publishBindings(minecraft);
		// Minecraft's camera mode follows Skyrim's view, so Minecraft's HUD behaves as in Minecraft (no crosshair in
		// third person). Skyrim's F toggles only first and third person; Minecraft's front view is not supported yet.
		CameraType wantCamera = AvatarLink.skyrimFirstPerson() ? CameraType.FIRST_PERSON : CameraType.THIRD_PERSON_BACK;
		if (minecraft.options.getCameraType() != wantCamera) minecraft.options.setCameraType(wantCamera);
		SkyrimInput.drain(minecraft);
		readyplayer2.minecraft.client.visit.SteveVisit.beginFrame(minecraft);  // step 5e-4: he looks where Skyrim's camera looks
		readyplayer2.minecraft.client.visit.SkyrimPeople.frame(minecraft);  // step 5e-2: Skyrim's people where Skyrim has them
	}

	/**
	 * Controls follow the character (owner, November 15, 2026): while Steve is in Skyrim his keys are Minecraft's keys,
	 * read from Minecraft's own settings, so rebinding a key in Minecraft carries over. Skyrim gets the movement keys
	 * (it still moves him until step 5e-4) and the map of every key Minecraft uses.
	 */
	private static void publishBindings(Minecraft minecraft) {
		var o = minecraft.options;
		KeyMapping[] actions = { o.keyUp, o.keyDown, o.keyLeft, o.keyRight, o.keyJump, o.keyShift, o.keySprint, o.keyTogglePerspective };
		int[] codes = new int[actions.length];
		for (int i = 0; i < actions.length; i++) codes[i] = keyboardCode(actions[i]);
		long[] bound = new long[8];
		for (KeyMapping mapping : o.keyMappings) {
			int code = keyboardCode(mapping);
			if (code > 0 && code < 512) bound[code >>> 6] |= 1L << (code & 63);
		}
		int options = (o.toggleCrouch().get() ? AvatarProto.OPT_TOGGLE_SNEAK : 0) | (o.toggleSprint().get() ? AvatarProto.OPT_TOGGLE_SPRINT : 0);
		AvatarLink.setBindings(codes, bound, options);
	}

	private static int keyboardCode(KeyMapping mapping) {
		InputConstants.Key key = ((KeyMappingAccessor) mapping).readyplayer2$key();
		return key.getType() == InputConstants.Type.KEYBOARD ? key.getValue() : 0;
	}

	/** After GameRenderer.render(): tell Skyrim what is on screen and send it the HUD picture. */
	public static void afterRender(Minecraft minecraft) {
		if (!active) return;
		int flags = AvatarProto.MC_OVERLAY_ON;
		if (minecraft.gui.screen() != null) flags |= AvatarProto.MC_SCREEN_OPEN;
		else if (minecraft.options.getCameraType().isFirstPerson() && !minecraft.gui.hud.isHidden()) flags |= AvatarProto.MC_CROSSHAIR;
		AvatarLink.setMcState(flags, minecraft.getWindow().getGuiScale());
		OverlayExporter.capture(minecraft);
	}

	private static void start(Minecraft minecraft) {
		active = true;
		savedCamera = minecraft.options.getCameraType();
		AvatarLink.skipInput();  // nothing typed before now is meant for Minecraft
		ReadyPlayer2.LOGGER.info("Steve in Skyrim: Skyrim now drives Minecraft's input; Minecraft's HUD goes to Skyrim");
	}

	private static void stop(Minecraft minecraft) {
		SkyrimInput.releaseAll(minecraft);
		active = false;
		// Minecraft thinks it holds the mouse (it "grabbed" it while it believed it had focus), but it never did.
		// Forget that quietly, without moving the real pointer; a click grabs it for real once Minecraft is in front.
		((MouseHandlerAccessor) minecraft.mouseHandler).readyplayer2$setMouseGrabbed(false);
		restoreWindow(minecraft);
		if (savedCamera != null) minecraft.options.setCameraType(savedCamera);
		AvatarLink.setMcState(0, 0);
		ReadyPlayer2.LOGGER.info("Steve in Skyrim: Minecraft has its own input again");
	}

	private static void fitWindow(Minecraft minecraft) {
		int w = Math.min(AvatarLink.viewportWidth(), AvatarProto.MAX_OVERLAY_W);
		int h = Math.min(AvatarLink.viewportHeight(), AvatarProto.MAX_OVERLAY_H);
		if (w <= 0 || h <= 0 || (w == lastViewportW && h == lastViewportH)) return;
		lastViewportW = w;
		lastViewportH = h;
		if (minecraft.options.fullscreen().get()) {
			ReadyPlayer2.LOGGER.info("Steve in Skyrim: Minecraft is full screen, so its HUD is scaled to Skyrim's {}x{}", w, h);
			return;
		}
		Window window = minecraft.getWindow();
		if (window.getScreenWidth() == w && window.getScreenHeight() == h) return;
		if (!resized) {
			savedWidth = window.getScreenWidth();
			savedHeight = window.getScreenHeight();
			resized = true;
		}
		window.setWindowed(w, h);
		ReadyPlayer2.LOGGER.info("Steve in Skyrim: Minecraft's window sized to Skyrim's picture, {}x{} (was {}x{})", w, h, savedWidth, savedHeight);
	}

	private static void restoreWindow(Minecraft minecraft) {
		lastViewportW = lastViewportH = 0;
		if (!resized) return;
		resized = false;
		minecraft.getWindow().setWindowed(savedWidth, savedHeight);
		ReadyPlayer2.LOGGER.info("Steve in Skyrim: Minecraft's window back to {}x{}", savedWidth, savedHeight);
	}
}
