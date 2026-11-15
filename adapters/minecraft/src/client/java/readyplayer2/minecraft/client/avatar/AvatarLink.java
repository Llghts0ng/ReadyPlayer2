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

	/** Counts hotbar key presses in Skyrim; hotbarSlot() is the slot last chosen (0-8). */
	public static int hotbarSeq() {
		MemorySegment s = shm;
		return s == null ? 0 : s.get(JAVA_INT, H_HOTBAR_SEQ);
	}

	public static int hotbarSlot() {
		MemorySegment s = shm;
		return s == null ? 0 : s.get(JAVA_INT, H_HOTBAR_SLOT);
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
			AvatarExporter.reset();
			shm = seg;
			ReadyPlayer2.LOGGER.info("Avatar link: connected to Skyrim (pid {})", skyrimPid);
		} catch (Throwable t) {
			ReadyPlayer2.LOGGER.error("Avatar link: could not open Skyrim's shared memory", t);
		}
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
