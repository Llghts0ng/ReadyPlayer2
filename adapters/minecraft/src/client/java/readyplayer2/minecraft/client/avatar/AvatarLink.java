// Adapted from SkyCraft's SkyLink (https://github.com/chasmlol/SkyCraft), Copyright (c) 2026 chasmlol,
// MIT License; see third_party/skycraft.md. Changes for Ready Player-2 are GPL-3.0-or-later.
package readyplayer2.minecraft.client.avatar;

import static java.lang.foreign.ValueLayout.*;
import static readyplayer2.minecraft.client.avatar.AvatarProto.*;

import java.lang.foreign.Arena;
import java.lang.foreign.FunctionDescriptor;
import java.lang.foreign.Linker;
import java.lang.foreign.MemorySegment;
import java.lang.foreign.SymbolLookup;
import java.lang.invoke.MethodHandle;
import java.lang.invoke.VarHandle;
import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;
import readyplayer2.minecraft.ReadyPlayer2;

/**
 * Minecraft's end of the avatar link (step 5b): shared memory that Skyrim creates, carrying Steve's
 * posed body every frame. Trips and events still go through the hub bridge; this is only for data
 * sent every frame, where a local shared-memory ring is faster than a socket.
 */
public final class AvatarLink {
	private static final int FILE_MAP_ALL_ACCESS = 0xF001F;
	private static final long HEARTBEAT_TIMEOUT_MS = 8000;  // Skyrim's loading screens stall it for seconds
	private static final VarHandle LONG = JAVA_LONG.varHandle();
	private static final VarHandle INT = JAVA_INT.varHandle();

	private static final MethodHandle OPEN_FILE_MAPPING;
	private static final MethodHandle MAP_VIEW_OF_FILE;
	private static final MethodHandle GET_TICK_COUNT64;
	private static final MethodHandle GET_CURRENT_PROCESS_ID;

	static {
		Linker linker = Linker.nativeLinker();
		SymbolLookup k32 = SymbolLookup.libraryLookup("kernel32", Arena.global());
		OPEN_FILE_MAPPING = linker.downcallHandle(k32.find("OpenFileMappingW").orElseThrow(), FunctionDescriptor.of(ADDRESS, JAVA_INT, JAVA_INT, ADDRESS));
		MAP_VIEW_OF_FILE = linker.downcallHandle(k32.find("MapViewOfFile").orElseThrow(), FunctionDescriptor.of(ADDRESS, ADDRESS, JAVA_INT, JAVA_INT, JAVA_INT, JAVA_LONG));
		GET_TICK_COUNT64 = linker.downcallHandle(k32.find("GetTickCount64").orElseThrow(), FunctionDescriptor.of(JAVA_LONG));
		GET_CURRENT_PROCESS_ID = linker.downcallHandle(k32.find("GetCurrentProcessId").orElseThrow(), FunctionDescriptor.of(JAVA_INT));
	}

	private static volatile MemorySegment shm;
	private static long lastOpenAttempt;
	private static int skyrimPid;

	private AvatarLink() {}

	private static long tickCount() {
		try {
			return (long) GET_TICK_COUNT64.invokeExact();
		} catch (Throwable t) {
			return 0;
		}
	}

	/** True when a live Skyrim is on the other end. */
	public static boolean active() {
		MemorySegment s = shm;
		return s != null && tickCount() - (long) LONG.getAcquire(s, H_SKYRIM_HEARTBEAT) < HEARTBEAT_TIMEOUT_MS;
	}

	/** How fast Skyrim moves Steve, horizontally (Skyrim units per second). */
	public static float skyrimSpeed() {
		MemorySegment s = shm;
		return s == null ? 0 : s.get(JAVA_FLOAT, H_SPEED);
	}

	/** Where Skyrim's camera looks, and the direction Steve last moved in (degrees; headings clockwise from Skyrim north). */
	public static float lookYaw() {
		MemorySegment s = shm;
		return s == null ? 0 : s.get(JAVA_FLOAT, H_LOOK_YAW);
	}

	public static float lookPitch() {
		MemorySegment s = shm;
		return s == null ? 0 : s.get(JAVA_FLOAT, H_LOOK_PITCH);
	}

	public static float moveYaw() {
		MemorySegment s = shm;
		return s == null ? 0 : s.get(JAVA_FLOAT, H_MOVE_YAW);
	}

	/** Tells Skyrim his body heading by Minecraft's rules (valid false: Skyrim uses its own body's heading). */
	public static void setBodyYaw(float yaw, boolean valid) {
		MemorySegment s = shm;
		if (s == null) return;
		s.set(JAVA_FLOAT, H_MC_BODY_YAW, yaw);
		s.set(JAVA_INT, H_MC_BODY_VALID, valid ? 1 : 0);
	}

	private static int flags() {
		MemorySegment s = shm;
		return s == null ? 0 : s.get(JAVA_INT, H_MOTION_FLAGS);
	}

	public static boolean skyrimSwimming() {
		return (flags() & 4) != 0;
	}

	public static boolean skyrimFirstPerson() {
		return (flags() & 8) != 0;
	}

	/** Counts the swings Skyrim has started (Minecraft swings once per new count). */
	public static int attackCount() {
		MemorySegment s = shm;
		return s == null ? 0 : s.get(JAVA_INT, H_ATTACK_COUNT);
	}

	/** True while Steve attacks in Skyrim. */
	public static boolean skyrimAttacking() {
		MemorySegment s = shm;
		return s != null && (s.get(JAVA_INT, H_MOTION_FLAGS) & 2) != 0;
	}

	/** The Skyrim process on the other end (changes when Skyrim restarts; 0 before the first link). */
	public static int skyrimPid() {
		return skyrimPid;
	}

	/** True while Steve sneaks in Skyrim. */
	public static boolean skyrimSneaking() {
		MemorySegment s = shm;
		return s != null && (s.get(JAVA_INT, H_MOTION_FLAGS) & 1) != 0;
	}

	/** True while Skyrim shows Steve and so wants him captured. */
	public static boolean wanted() {
		MemorySegment s = shm;
		return s != null && active() && s.get(JAVA_INT, H_WANT_AVATAR) != 0;
	}

	/** Opens the mapping when Skyrim has made it (at most once a second) and beats our heartbeat. Render thread. */
	public static void poll() {
		MemorySegment s = shm;
		if (s != null) {
			LONG.setRelease(s, H_MC_HEARTBEAT, tickCount());
			int pid = s.get(JAVA_INT, H_SKYRIM_PID);
			if (pid != skyrimPid) {
				// Skyrim restarted with a fresh ring: everything it caches (textures) must go again.
				skyrimPid = pid;
				AvatarExporter.reset();
				overlayBack = 1;  // Skyrim reset its overlay slots too
				ReadyPlayer2.LOGGER.info("Avatar link: Skyrim instance changed (pid {})", pid);
			}
			return;
		}
		long now = System.currentTimeMillis();
		if (now - lastOpenAttempt < 1000) return;
		lastOpenAttempt = now;
		try (Arena arena = Arena.ofConfined()) {
			MemorySegment handle = (MemorySegment) OPEN_FILE_MAPPING.invokeExact(FILE_MAP_ALL_ACCESS, 0, arena.allocateFrom(MAPPING_NAME, StandardCharsets.UTF_16LE));
			if (handle.address() == 0) return;  // Skyrim is not running (or not loaded yet)
			MemorySegment view = (MemorySegment) MAP_VIEW_OF_FILE.invokeExact(handle, FILE_MAP_ALL_ACCESS, 0, 0, 0L);
			if (view.address() == 0) {
				ReadyPlayer2.LOGGER.error("Avatar link: MapViewOfFile failed");
				return;
			}
			MemorySegment seg = view.reinterpret(MAPPING_BYTES);
			if (seg.get(JAVA_INT, H_MAGIC) != MAGIC || seg.get(JAVA_INT, H_VERSION) != VERSION) {
				ReadyPlayer2.LOGGER.error("Avatar link: Skyrim's plugin speaks another version ({}); expected {}", seg.get(JAVA_INT, H_VERSION), VERSION);
				return;
			}
			seg.set(JAVA_INT, H_MC_PID, (int) GET_CURRENT_PROCESS_ID.invokeExact());
			LONG.setRelease(seg, H_MC_HEARTBEAT, tickCount());
			skyrimPid = seg.get(JAVA_INT, H_SKYRIM_PID);
			overlayBack = 1;
			AvatarExporter.reset();
			shm = seg;
			ReadyPlayer2.LOGGER.info("Avatar link: connected to Skyrim (pid {})", skyrimPid);
		} catch (Throwable t) {
			ReadyPlayer2.LOGGER.error("Avatar link: could not open Skyrim's shared memory", t);
		}
	}

	// --- Step 5e-1: being Steve in Skyrim (input to Minecraft, Minecraft's HUD over Skyrim) ---------------------

	/** True while Skyrim is the front window (the player is looking at Skyrim). */
	public static boolean skyrimFront() {
		MemorySegment s = shm;
		return s != null && active() && (int) INT.getAcquire(s, H_SKYRIM_FRONT) != 0;
	}

	/** Skyrim's picture size in pixels (0 before Skyrim has drawn a frame). */
	public static int viewportWidth() {
		MemorySegment s = shm;
		return s == null ? 0 : s.get(JAVA_INT, H_VIEWPORT_W);
	}

	public static int viewportHeight() {
		MemorySegment s = shm;
		return s == null ? 0 : s.get(JAVA_INT, H_VIEWPORT_H);
	}

	/** What Skyrim needs to know to draw our HUD: MC_* flags and the GUI scale. */
	public static void setMcState(int flags, int guiScale) {
		MemorySegment s = shm;
		if (s == null) return;
		s.set(JAVA_INT, H_MC_GUI_SCALE, guiScale);
		INT.setRelease(s, H_MC_FLAGS, flags);
	}

	/** Controls follow the character: Minecraft's keys for the movement controls and the map of every bound key. */
	public static void setBindings(int[] actions, long[] boundMap, int options) {
		MemorySegment s = shm;
		if (s == null) return;
		for (int i = 0; i < actions.length && i < 8; i++) s.set(JAVA_INT, H_BIND_ACTIONS + 4L * i, actions[i]);
		for (int i = 0; i < boundMap.length && i < 8; i++) s.set(JAVA_LONG, H_BIND_MAP + 8L * i, boundMap[i]);
		s.set(JAVA_INT, H_MC_OPTIONS, options);
	}

	/** Asks Skyrim to open its own menu (save, load, map, journal); the temporary button in Minecraft's pause menu. */
	public static void requestSkyrimMenu() {
		MemorySegment s = shm;
		if (s != null) INT.getAndAdd(s, H_SKYRIM_MENU_SEQ, 1);
	}

	public interface InputSink {
		void accept(int type, int code, int a, int b, int c);
	}

	/** Hands every input event Skyrim queued to the sink, oldest first (SkyCraft's SkyLink.drainInput). Render thread. */
	public static void drainInput(InputSink sink) {
		MemorySegment s = shm;
		if (s == null) return;
		long base = OFF_INPUT_RING;
		long head = (long) LONG.getAcquire(s, base + IR_HEAD);
		long tail = s.get(JAVA_LONG, base + IR_TAIL);
		if (head - tail > INPUT_ENTRIES) tail = head - INPUT_ENTRIES;  // Skyrim lapped us; the oldest are gone
		while (tail < head) {
			long e = base + IR_DATA + (tail & (INPUT_ENTRIES - 1)) * 16L;
			int type = Short.toUnsignedInt(s.get(JAVA_SHORT, e));
			int code = Short.toUnsignedInt(s.get(JAVA_SHORT, e + 2));
			int a = s.get(JAVA_INT, e + 4), b = s.get(JAVA_INT, e + 8), c = s.get(JAVA_INT, e + 12);
			tail++;
			sink.accept(type, code, a, b, c);
		}
		LONG.setRelease(s, base + IR_TAIL, tail);
	}

	/** Throws away input queued while nobody was reading it (Skyrim was not showing Steve, or we were not linked). */
	public static void skipInput() {
		MemorySegment s = shm;
		if (s != null) LONG.setRelease(s, OFF_INPUT_RING + IR_TAIL, (long) LONG.getAcquire(s, OFF_INPUT_RING + IR_HEAD));
	}

	private static int overlayBack = 1;  // our private slot; Skyrim's front starts at 2, the middle at 0

	/** Where the next HUD picture goes. */
	public static long overlayBackSlotOffset() {
		return OFF_OVERLAY_PIXELS + overlayBack * OVERLAY_SLOT_BYTES;
	}

	/** Publishes the picture just written into the back slot (SkyCraft's triple-buffer swap). */
	public static void publishOverlay(int width, int height, boolean bottomUp, long frameId) {
		MemorySegment s = shm;
		if (s == null) return;
		long hdr = OFF_OVERLAY_CTL + OC_SLOT_HEADERS + overlayBack * SLOT_HEADER_BYTES;
		s.set(JAVA_INT, hdr, width);
		s.set(JAVA_INT, hdr + 4, height);
		s.set(JAVA_INT, hdr + 8, bottomUp ? 1 : 0);
		s.set(JAVA_LONG, hdr + 16, frameId);
		int old = (int) INT.getAndSet(s, OFF_OVERLAY_CTL + OC_STATE, overlayBack | OVERLAY_DIRTY);
		overlayBack = old & 3;
		LONG.getAndAdd(s, OFF_OVERLAY_CTL + OC_FRAMES, 1L);
	}

	public static MemorySegment segment() {
		return shm;
	}

	/** One message (header bytes, then body bytes), waiting briefly for space. False if it never fit. */
	public static boolean writeRender(int type, ByteBuffer header, ByteBuffer body) {
		return writeRender(type, header, body, 500);
	}

	/** Like writeRender, but gives up at once when the ring is full (per-frame data the next frame replaces). */
	public static boolean tryWriteRender(int type, ByteBuffer header, ByteBuffer body) {
		return writeRender(type, header, body, 1);
	}

	private static synchronized boolean writeRender(int type, ByteBuffer header, ByteBuffer body, int attempts) {
		MemorySegment s = shm;
		if (s == null || !active()) return false;
		int payload = header.remaining() + (body != null ? body.remaining() : 0);
		long msgBytes = (8 + payload + 7) & ~7L;
		if (msgBytes > RR_DATA_BYTES / 2) {
			ReadyPlayer2.LOGGER.warn("Avatar link: message too large ({} bytes)", msgBytes);
			return false;
		}
		long base = OFF_RENDER_RING;
		for (int attempt = 0; attempt < attempts; attempt++) {
			long head = s.get(JAVA_LONG, base + RR_HEAD);
			long tail = (long) LONG.getAcquire(s, base + RR_TAIL);
			long pos = head % RR_DATA_BYTES;
			long pad = pos + msgBytes > RR_DATA_BYTES ? RR_DATA_BYTES - pos : 0;
			if (RR_DATA_BYTES - (head - tail) < msgBytes + pad) {
				if (attempt + 1 >= attempts) break;
				try {
					Thread.sleep(2);
				} catch (InterruptedException e) {
					return false;
				}
				continue;
			}
			if (pad > 0) {
				s.set(JAVA_INT, base + RR_DATA + pos, REN_PAD);
				s.set(JAVA_INT, base + RR_DATA + pos + 4, 0);
				head += pad;
				pos = 0;
			}
			long at = base + RR_DATA + pos;
			s.set(JAVA_INT, at, type);
			s.set(JAVA_INT, at + 4, payload);
			MemorySegment.copy(MemorySegment.ofBuffer(header), 0, s, at + 8, header.remaining());
			if (body != null && body.remaining() > 0) {
				MemorySegment.copy(MemorySegment.ofBuffer(body), 0, s, at + 8 + header.remaining(), body.remaining());
			}
			LONG.setRelease(s, base + RR_HEAD, head + msgBytes);
			return true;
		}
		return false;
	}
}
