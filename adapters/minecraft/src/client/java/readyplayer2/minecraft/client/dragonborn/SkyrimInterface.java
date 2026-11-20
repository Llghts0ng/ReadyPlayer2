package readyplayer2.minecraft.client.dragonborn;

import com.mojang.blaze3d.platform.NativeImage;
import java.lang.foreign.MemorySegment;
import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.GuiGraphicsExtractor;
import net.minecraft.client.renderer.RenderPipelines;
import net.minecraft.client.renderer.texture.DynamicTexture;
import net.minecraft.resources.Identifier;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import readyplayer2.minecraft.client.avatar.AvatarLink;

/**
 * Step 6c-1: the Dragonborn's Skyrim interface over Minecraft (docs/research/skyrim-interface-in-minecraft.md, DECIDED by the
 * owner, November 20, 2026). An overlay: while he visits, Skyrim draws its HUD and menus into a see-through picture of its
 * own (adapters/skyrim/src/SkyrimInterface.cpp) and sends it through the avatar link; we lay it over our frame in place of
 * Minecraft's own crosshair, hotbar, hearts, hunger and effects (HudSkyrimInterfaceMixin). Chat, titles and our screens stay
 * Minecraft's for now (tests).
 *
 * The picture is stretched over our whole window. It matches exactly when Skyrim's picture and our window are the same size;
 * otherwise Skyrim's layout is scaled (UNVERIFIED how that looks; to settle in 6c-2).
 */
public final class SkyrimInterface {
	private static final Logger LOG = LoggerFactory.getLogger("ReadyPlayer2/SkyrimInterface");
	private static final Identifier ID = Identifier.fromNamespaceAndPath("readyplayer2", "skyrim_interface");

	private static DynamicTexture texture;
	private static int width, height;
	private static boolean have;  // a picture from this visit is in the texture
	private static long pictures, lastReport;

	private SkyrimInterface() {}

	/** Just before Minecraft draws a frame (on the render thread): take Skyrim's newest picture, if any. */
	public static void beforeRender(Minecraft minecraft) {
		if (DragonbornControls.currentVisit() == null) {
			if (have) {
				have = false;
				LOG.info("Skyrim interface: off ({} pictures shown); Minecraft's own HUD is back", pictures);
			}
			return;
		}
		AvatarLink.SkyUiFrame frame = AvatarLink.acquireSkyUi();
		MemorySegment shm = AvatarLink.segment();
		if (frame == null || shm == null) return;
		if (texture == null || width != frame.width() || height != frame.height()) {
			if (texture != null) minecraft.getTextureManager().release(ID);
			texture = new DynamicTexture(() -> "Ready Player-2 Skyrim interface", frame.width(), frame.height(), true);
			minecraft.getTextureManager().register(ID, texture);
			width = frame.width();
			height = frame.height();
			LOG.info("Skyrim interface: picture {}x{} for our window {}x{}", width, height,
				minecraft.getWindow().getWidth(), minecraft.getWindow().getHeight());
		}
		NativeImage image = texture.getPixels();
		if (image == null) return;
		long bytes = (long) width * height * 4L;
		MemorySegment.copy(shm, frame.offset(), MemorySegment.ofBuffer(image.getPixelBytes()), 0, bytes);
		texture.upload();
		pictures++;
		if (!have) {
			have = true;
			LOG.info("Skyrim interface: on: Skyrim's HUD replaces Minecraft's");
		}
		long now = System.currentTimeMillis();
		if (now - lastReport > 10_000) {
			lastReport = now;
			LOG.info("Skyrim interface: {} pictures shown so far", pictures);
		}
	}

	/** True while Skyrim's interface replaces Minecraft's HUD. */
	public static boolean shown() {
		return have && DragonbornControls.currentVisit() != null;
	}

	/** Draws Skyrim's picture over the whole window (premultiplied alpha). */
	public static void draw(GuiGraphicsExtractor graphics) {
		if (!shown()) return;
		graphics.blit(RenderPipelines.GUI_TEXTURED_PREMULTIPLIED_ALPHA, ID, 0, 0, 0.0F, 0.0F, graphics.guiWidth(), graphics.guiHeight(),
			width, height, width, height);
	}
}
