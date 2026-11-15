// Adapted from SkyCraft's FrameExporter (https://github.com/chasmlol/SkyCraft), Copyright (c) 2026 chasmlol,
// MIT License; see third_party/skycraft.md. Changes for Ready Player-2 are GPL-3.0-or-later.
package readyplayer2.minecraft.client.avatar;

import com.mojang.blaze3d.pipeline.RenderTarget;
import com.mojang.blaze3d.systems.RenderSystem;
import com.mojang.renderpearl.api.buffers.GpuBuffer;
import com.mojang.renderpearl.api.buffers.GpuBufferSlice;
import com.mojang.renderpearl.api.textures.GpuTexture;
import java.lang.foreign.MemorySegment;
import net.minecraft.client.Minecraft;
import readyplayer2.minecraft.ReadyPlayer2;

/**
 * Step 5e-1: Minecraft's HUD and menus over Skyrim. While Skyrim drives Steve, Minecraft draws no world
 * (GameRendererMixin), so its main picture is only the HUD and any open screen (inventory, chat, pause menu) on a
 * transparent background. This copies that picture back from the graphics card and hands it to Skyrim through the
 * avatar link's overlay slots; Skyrim draws it over its own frame (adapters/skyrim/src/Overlay.cpp).
 *
 * The copy is asynchronous: a frame goes into one of three staging buffers and is shipped once the graphics card
 * says the copy finished, usually a frame later.
 */
public final class OverlayExporter {
	private static final int STAGING = 3;
	private static final int FREE = 0, PENDING = 1, READY = 2;

	private static final Staging[] staging = new Staging[STAGING];
	private static long nextFrameId = 1;
	private static boolean loggedFormat;

	private static final class Staging {
		GpuBuffer buffer;
		int width, height;
		volatile int state = FREE;
		long frameId;
	}

	private OverlayExporter() {}

	/** After GameRenderer.render(): queue this frame's picture and ship the newest finished one. */
	public static void capture(Minecraft minecraft) {
		shipReadyFrames();

		RenderTarget target = minecraft.gameRenderer.mainRenderTarget();
		GpuTexture color = target.getColorTexture();
		if (color == null) return;
		int width = target.width, height = target.height;
		if (width > AvatarProto.MAX_OVERLAY_W || height > AvatarProto.MAX_OVERLAY_H) return;
		if (!loggedFormat) {
			loggedFormat = true;
			ReadyPlayer2.LOGGER.info("Steve in Skyrim: sending Minecraft's HUD at {}x{} ({})", width, height, color.getFormat());
		}

		Staging slot = null;
		for (Staging s : staging) {
			if (s != null && s.state == FREE) {
				slot = s;
				break;
			}
		}
		if (slot == null) {
			for (int i = 0; i < STAGING; i++) {
				if (staging[i] == null) {
					staging[i] = slot = new Staging();
					break;
				}
			}
		}
		if (slot == null) return;  // all three still in flight: skip this frame

		long bytes = (long) width * height * 4L;
		if (slot.buffer == null || slot.width != width || slot.height != height) {
			if (slot.buffer != null) slot.buffer.close();
			slot.buffer = RenderSystem.getDevice().createBuffer(() -> "Ready Player-2 HUD readback", 9, bytes);  // map-read | copy-dst
			slot.width = width;
			slot.height = height;
		}
		final Staging captured = slot;
		captured.state = PENDING;
		captured.frameId = nextFrameId++;
		RenderSystem.getDevice().createCommandEncoder().copyTextureToBuffer(color, captured.buffer, 0L, () -> captured.state = READY, 0);
	}

	/** Copies the newest finished picture into the link and drops older ones. */
	private static void shipReadyFrames() {
		Staging newest = null;
		for (Staging s : staging) {
			if (s != null && s.state == READY && (newest == null || s.frameId > newest.frameId)) newest = s;
		}
		if (newest == null) return;
		MemorySegment shm = AvatarLink.segment();
		if (shm != null) {
			long bytes = (long) newest.width * newest.height * 4L;
			try (GpuBufferSlice.MappedView view = newest.buffer.map(true, false)) {
				MemorySegment src = MemorySegment.ofBuffer(view.data());
				MemorySegment.copy(src, 0, shm, AvatarLink.overlayBackSlotOffset(), Math.min(bytes, src.byteSize()));
			}
			AvatarLink.publishOverlay(newest.width, newest.height, true, newest.frameId);  // OpenGL rows run bottom-up
		}
		for (Staging s : staging) {
			if (s != null && s.state == READY && s.frameId <= newest.frameId) s.state = FREE;
		}
	}
}
