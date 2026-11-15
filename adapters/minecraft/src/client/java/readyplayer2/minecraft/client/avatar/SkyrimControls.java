package readyplayer2.minecraft.client.avatar;

import com.mojang.blaze3d.platform.Window;
import net.minecraft.client.Minecraft;
import readyplayer2.minecraft.ReadyPlayer2;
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
			AvatarLink.skipInput();
			AvatarLink.setMcState(0, 0);
			return;
		}
		fitWindow(minecraft);
		SkyrimInput.drain(minecraft);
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
