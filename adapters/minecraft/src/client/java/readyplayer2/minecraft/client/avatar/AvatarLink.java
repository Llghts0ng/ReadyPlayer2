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
import org.jspecify.annotations.Nullable;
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

	/** Step 5d-7a: Skyrim's terrain request number (changes when it wants our terrain; 0: none). */
	public static int terrainRequest() {
		MemorySegment s = shm;
		return s != null && active() ? (int) INT.getAcquire(s, H_TERRAIN_REQUEST) : 0;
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

	// --- Step 6d-1: the mobs near the visiting Dragonborn (us -> Skyrim) -------------------------------------------------

	/** One mob for Skyrim's stand-ins. */
	public record Mob(int id, int flags, double x, double y, double z, float yaw, float width, float height, float health, float maxHealth, String name) {}

	/** Writes the mob table (Skyrim keeps an invisible stand-in for each; adapters/skyrim/src/McMobs.cpp). */
	public static void writeMobs(java.util.List<Mob> mobs, int frame) {
		MemorySegment s = shm;
		if (s == null) return;
		long b = OFF_MOBS;
		int count = Math.min(mobs.size(), MAX_MOBS);
		int seq = s.get(JAVA_INT, b);
		INT.setRelease(s, b, seq + 1);
		s.set(JAVA_INT, b + 4, count);
		s.set(JAVA_INT, b + 8, frame);
		for (int i = 0; i < count; i++) {
			Mob m = mobs.get(i);
			long r = b + 0x40 + (long) i * MOB_BYTES;
			s.set(JAVA_INT, r, m.id());
			s.set(JAVA_INT, r + 4, m.flags());  // MOB_HOSTILE, MOB_TALKS
			s.set(JAVA_DOUBLE, r + 8, m.x());
			s.set(JAVA_DOUBLE, r + 16, m.y());
			s.set(JAVA_DOUBLE, r + 24, m.z());
			s.set(JAVA_FLOAT, r + 32, m.yaw());
			s.set(JAVA_FLOAT, r + 36, m.width());
			s.set(JAVA_FLOAT, r + 40, m.height());
			s.set(JAVA_FLOAT, r + 44, m.health());
			s.set(JAVA_FLOAT, r + 48, m.maxHealth());
			s.set(JAVA_INT, r + 52, 0);
			byte[] name = m.name().getBytes(StandardCharsets.UTF_8);
			int n = Math.min(name.length, 39);
			MemorySegment.copy(MemorySegment.ofArray(name), 0, s, r + 56, n);
			s.set(JAVA_BYTE, r + 56 + n, (byte) 0);
		}
		INT.setRelease(s, b, seq + 2);
	}

	// --- Step 6c-1: the Dragonborn's Skyrim interface (Skyrim -> us; the same triple buffer, the other way) ------------

	/** A picture of Skyrim's interface: its pixels are at {@code offset} in {@link #segment()} (RGBA8, premultiplied, top-down). */
	public record SkyUiFrame(long offset, int width, int height, long frameId) {}

	private static int skyUiFront = 2;  // our slot; Skyrim's back starts at 1, the middle at 0

	/** A newer interface picture than last time (valid until the next call), or null: keep the last one. */
	public static @Nullable SkyUiFrame acquireSkyUi() {
		MemorySegment s = shm;
		if (s == null) return null;
		int state = (int) INT.getAcquire(s, OFF_SKY_UI_CTL + OC_STATE);
		if ((state & OVERLAY_DIRTY) == 0) return null;
		skyUiFront = ((int) INT.getAndSet(s, OFF_SKY_UI_CTL + OC_STATE, skyUiFront)) & 3;
		long hdr = OFF_SKY_UI_CTL + OC_SLOT_HEADERS + skyUiFront * SLOT_HEADER_BYTES;
		int width = s.get(JAVA_INT, hdr), height = s.get(JAVA_INT, hdr + 4);
		if (width <= 0 || height <= 0 || width > MAX_OVERLAY_W || height > MAX_OVERLAY_H) return null;
		return new SkyUiFrame(OFF_SKY_UI_PIXELS + skyUiFront * OVERLAY_SLOT_BYTES, width, height, s.get(JAVA_LONG, hdr + 16));
	}

	// --- Step 5e-4: Minecraft movement (adapted from SkyCraft's SkyLink seqlock state and collision ring) -------------

	/** What Skyrim says about its player and world this frame (Minecraft coordinates). */
	public record SkyVisit(int flags, int worldId, int collisionEpoch, int teleportSeq, double x, double y, double z, float yaw, float pitch, int groundMaterial) {
		public boolean inGame() {
			return (flags & SKY_IN_GAME) != 0;
		}

		public boolean loading() {
			return (flags & SKY_LOADING) != 0;
		}
	}

	// --- Step 5d-3: pose stream (protocol/avatar-link.md section 6) ------------------------------------------------

	/** One pose frame as received. Names are refreshed only when Skyrim's bone list changes. */
	public static final class PoseFrame {
		public int skeletonVersion = -1;
		public int boneCount;
		public int frame;
		public String[] names = new String[0];
		/** Since version 22: the live appearance file Skyrim exported (revision 0 and "" while there is none). */
		public int appearanceRevision;
		public String appearancePath = "";
		/** boneCount x 8 floats: translation x, y, z, rotation quaternion x, y, z, w, scale. */
		public final float[] bones = new float[MAX_POSE_BONES * 8];
	}

	/** Asks Skyrim to send (or stop sending) the Dragonborn's pose every frame. */
	public static void setWantPose(boolean want) {
		MemorySegment s = shm;
		if (s != null) INT.setRelease(s, H_WANT_POSE, want ? 1 : 0);
	}

	/**
	 * Copies Skyrim's newest complete pose into {@code into}. Returns false if there is none yet, Skyrim is not running,
	 * or it was being written three times running (the previous pose in {@code into} stays usable).
	 */
	private static final float[] POSE_SCRATCH = new float[MAX_POSE_BONES * 8];

	public static boolean readPose(PoseFrame into) {
		MemorySegment s = shm;
		if (s == null || !active()) return false;
		long b = OFF_POSE;
		float[] bones = POSE_SCRATCH;  // render thread only
		for (int attempt = 0; attempt < 3; attempt++) {
			int seq1 = (int) INT.getAcquire(s, b);
			if (seq1 == 0) return false;  // Skyrim has not written one yet
			if ((seq1 & 1) != 0) continue;
			int version = s.get(JAVA_INT, b + POSE_SKELETON_VERSION);
			int count = Math.min(s.get(JAVA_INT, b + POSE_BONE_COUNT), MAX_POSE_BONES);
			int frame = s.get(JAVA_INT, b + POSE_FRAME);
			int revision = s.get(JAVA_INT, b + POSE_APPEARANCE);
			String path = s.getString(b + POSE_PATH, StandardCharsets.UTF_8);  // each frame: a restarted Skyrim counts from 1 again
			String[] names = into.names;
			if (version != into.skeletonVersion) {
				names = new String[count];
				for (int i = 0; i < count; i++) names[i] = s.getString(b + POSE_NAMES + (long) i * POSE_NAME_BYTES, StandardCharsets.UTF_8);
			}
			MemorySegment.copy(s, JAVA_FLOAT, b + POSE_BONES, bones, 0, count * 8);
			VarHandle.loadLoadFence();
			if ((int) INT.getAcquire(s, b) != seq1) continue;
			into.skeletonVersion = version;
			into.boneCount = count;
			into.frame = frame;
			into.names = names;
			into.appearanceRevision = revision;
			into.appearancePath = path;
			System.arraycopy(bones, 0, into.bones, 0, count * 8);
			return true;
		}
		return false;
	}

	/**
	 * Step 5d-5: writes Steve's pose for Skyrim (OFF_MC_POSE; protocol/avatar-link.md section 6). Names are written only
	 * when {@code names} is not null (a new skeleton version). {@code bones}: count x 8 floats as in {@link PoseFrame}.
	 */
	public static void writeMcPose(int skeletonVersion, String @Nullable [] names, float[] bones, int count, int frame,
			int appearanceRevision, int overlay, String appearancePath) {
		MemorySegment s = shm;
		if (s == null || !active()) return;
		long b = OFF_MC_POSE;
		count = Math.min(count, MAX_POSE_BONES);
		int seq = (int) INT.getAcquire(s, b);
		INT.setRelease(s, b, seq + 1);  // odd: being written
		VarHandle.storeStoreFence();
		s.set(JAVA_INT, b + POSE_SKELETON_VERSION, skeletonVersion);
		s.set(JAVA_INT, b + POSE_BONE_COUNT, count);
		s.set(JAVA_INT, b + POSE_FRAME, frame);
		s.set(JAVA_DOUBLE, b + POSE_TIME, System.nanoTime() / 1e9);
		if (names != null) {
			for (int i = 0; i < count; i++) {
				long slot = b + POSE_NAMES + (long) i * POSE_NAME_BYTES;
				s.asSlice(slot, POSE_NAME_BYTES).fill((byte) 0);
				byte[] utf8 = names[i].getBytes(StandardCharsets.UTF_8);
				MemorySegment.copy(utf8, 0, s, JAVA_BYTE, slot, Math.min(utf8.length, POSE_NAME_BYTES - 1));
			}
		}
		MemorySegment.copy(bones, 0, s, JAVA_FLOAT, b + POSE_BONES, count * 8);
		s.set(JAVA_INT, b + POSE_APPEARANCE, appearanceRevision);
		s.set(JAVA_INT, b + POSE_OVERLAY, overlay);
		s.asSlice(b + POSE_PATH, POSE_PATH_BYTES).fill((byte) 0);
		byte[] path = appearancePath.getBytes(StandardCharsets.UTF_8);
		MemorySegment.copy(path, 0, s, JAVA_BYTE, b + POSE_PATH, Math.min(path.length, POSE_PATH_BYTES - 1));
		INT.setRelease(s, b, seq + 2);
	}

	/** Step 5d-7b: where Skyrim's movement has put the Dragonborn (Minecraft coordinates). */
	public record DragonVisit(int flags, int frame, double x, double y, double z, float yaw, float pitch, float camYaw, float camPitch, int[] skyrimKeys,
			double camX, double camY, double camZ) {
		/** Version 23 (camera parity): Skyrim sent where its camera is (camX, camY, camZ, Minecraft coordinates). */
		public boolean hasCamera() {
			return (flags & DV_CAMERA) != 0;
		}

		public boolean active() {
			return (flags & DV_ACTIVE) != 0;
		}

		/** Step 5d-7b2: Skyrim's own movement controls use this key (SDL scancode), so it is Skyrim's while our window drives him. */
		public boolean skyrimTakes(int scancode) {
			return scancode > 0 && scancode < 512 && ((skyrimKeys[scancode >>> 5] >>> (scancode & 31)) & 1) != 0;
		}
	}

	/** Step 5d-7b2: our window drives the Dragonborn: the keys we hand Skyrim (SDL bits) and our mouse's running totals. */
	public static void writeDragonDrive(boolean driving, int frame, long mouseX, long mouseY, int[] keysHeld, int mouseButtons, int wheel) {
		MemorySegment s = shm;
		if (s == null) return;
		long b = OFF_DRAGON_DRIVE;
		int seq = s.get(JAVA_INT, b);
		INT.setRelease(s, b, seq + 1);
		s.set(JAVA_INT, b + 8, driving ? 1 : 0);
		s.set(JAVA_INT, b + 12, frame);
		s.set(JAVA_LONG, b + 16, mouseX);
		s.set(JAVA_LONG, b + 24, mouseY);
		for (int i = 0; i < 16; i++) s.set(JAVA_INT, b + 32 + 4L * i, keysHeld[i]);
		s.set(JAVA_INT, b + 96, mouseButtons);  // version 25 (6c-2)
		s.set(JAVA_INT, b + 100, wheel);
		INT.setRelease(s, b, seq + 2);
	}

	/** Skyrim's latest Dragonborn visit, or null if there is none (or it was being written three times running). */
	public static DragonVisit readDragonVisit() {
		MemorySegment s = shm;
		if (s == null || !active()) return null;
		long b = OFF_DRAGON_VISIT;
		for (int attempt = 0; attempt < 3; attempt++) {
			int seq1 = (int) INT.getAcquire(s, b);
			if (seq1 == 0) return null;
			if ((seq1 & 1) != 0) continue;
			int[] keys = new int[16];
			for (int i = 0; i < 16; i++) keys[i] = s.get(JAVA_INT, b + 56 + 4L * i);
			DragonVisit v = new DragonVisit(s.get(JAVA_INT, b + 8), s.get(JAVA_INT, b + 12), s.get(JAVA_DOUBLE, b + 16), s.get(JAVA_DOUBLE, b + 24),
				s.get(JAVA_DOUBLE, b + 32), s.get(JAVA_FLOAT, b + 40), s.get(JAVA_FLOAT, b + 44), s.get(JAVA_FLOAT, b + 48), s.get(JAVA_FLOAT, b + 52), keys,
				s.get(JAVA_DOUBLE, b + 120), s.get(JAVA_DOUBLE, b + 128), s.get(JAVA_DOUBLE, b + 136));
			if ((int) INT.getAcquire(s, b) == seq1) return v;
		}
		return null;
	}

	/** Skyrim's latest visit state, or null if there is none (or it was being written three times running). */
	public static SkyVisit readSkyVisit() {
		MemorySegment s = shm;
		if (s == null || !active()) return null;
		long b = OFF_SKY_VISIT;
		for (int attempt = 0; attempt < 3; attempt++) {
			int seq1 = (int) INT.getAcquire(s, b);
			if ((seq1 & 1) != 0 || seq1 == 0) continue;
			SkyVisit v = new SkyVisit(s.get(JAVA_INT, b + 8), s.get(JAVA_INT, b + 12), s.get(JAVA_INT, b + 16), s.get(JAVA_INT, b + 20),
				s.get(JAVA_DOUBLE, b + 24), s.get(JAVA_DOUBLE, b + 32), s.get(JAVA_DOUBLE, b + 40), s.get(JAVA_FLOAT, b + 48), s.get(JAVA_FLOAT, b + 52),
				s.get(JAVA_INT, b + 56));  // groundMaterial (5e-3): SkyrimGround kind under Steve
			if ((int) INT.getAcquire(s, b) == seq1) return v;
		}
		return null;
	}

	/**
	 * Skyrim's latest water grid around Steve into {@code surface} (WATER_GRID_SIZE squared floats); returns
	 * {originX, originZ}, or null if there is none yet (or it was being written three times running).
	 */
	public static int[] readWaterGrid(float[] surface) {
		MemorySegment s = shm;
		if (s == null || !active()) return null;
		long b = OFF_WATER_GRID;
		for (int attempt = 0; attempt < 3; attempt++) {
			int seq1 = (int) INT.getAcquire(s, b);
			if (seq1 == 0) return null;  // Skyrim has not written one yet
			if ((seq1 & 1) != 0) continue;
			int originX = s.get(JAVA_INT, b + 8), originZ = s.get(JAVA_INT, b + 12);
			for (int i = 0; i < surface.length; i++) surface[i] = s.get(JAVA_FLOAT, b + 24 + i * 4L);
			java.lang.invoke.VarHandle.loadLoadFence();
			if ((int) INT.getAcquire(s, b) == seq1) return new int[] { originX, originZ };
		}
		return null;
	}

	// --- Step 5e-2: combat (adapted from SkyCraft's SkyLink actor table and event ring) ---------------------------------

	/** Skyrim's people near Steve into {@code out}; false (and {@code out} empty) if none were written or a read tore. */
	public static boolean readActors(java.util.List<readyplayer2.minecraft.combat.SkyrimActor> out) {
		out.clear();
		MemorySegment s = shm;
		if (s == null || !active()) return false;
		long b = OFF_ACTOR_TABLE;
		for (int attempt = 0; attempt < 4; attempt++) {
			int seq1 = (int) INT.getAcquire(s, b);
			if (seq1 == 0) return false;  // Skyrim has not written one yet
			if ((seq1 & 1) != 0) continue;
			int count = Math.clamp(s.get(JAVA_INT, b + AT_COUNT), 0, MAX_ACTORS);
			for (int i = 0; i < count; i++) {
				long r = b + AT_RECORDS + i * ACTOR_RECORD_BYTES;
				out.add(new readyplayer2.minecraft.combat.SkyrimActor(s.get(JAVA_INT, r), s.get(JAVA_INT, r + 4),
					s.get(JAVA_FLOAT, r + 8), s.get(JAVA_FLOAT, r + 12), s.get(JAVA_FLOAT, r + 16), s.get(JAVA_FLOAT, r + 20),
					s.get(JAVA_FLOAT, r + 24), s.get(JAVA_FLOAT, r + 28), readName(s, r + 40, 24)));
			}
			java.lang.invoke.VarHandle.loadLoadFence();
			if ((int) INT.getAcquire(s, b) == seq1) return true;
			out.clear();
		}
		return false;
	}

	private static String readName(MemorySegment s, long off, int max) {
		byte[] bytes = new byte[max];
		int n = 0;
		while (n < max) {
			byte c = s.get(JAVA_BYTE, off + n);
			if (c == 0) break;
			bytes[n++] = c;
		}
		return new String(bytes, 0, n, StandardCharsets.UTF_8);
	}

	/** Queues an event for Skyrim (EV_*); dropped if Skyrim is a whole ring behind. */
	public static synchronized void pushEvent(int type, int formId, float a, float b, float c, float d, int flags, int weapon) {
		MemorySegment s = shm;
		if (s == null) return;
		long base = OFF_EVENT_RING;
		long head = s.get(JAVA_LONG, base + ER_HEAD);
		long tail = (long) LONG.getAcquire(s, base + ER_TAIL);
		if (head - tail >= EVENT_ENTRIES) return;
		long e = base + ER_DATA + (head & (EVENT_ENTRIES - 1)) * EVENT_BYTES;
		s.set(JAVA_INT, e, type);
		s.set(JAVA_INT, e + 4, formId);
		s.set(JAVA_FLOAT, e + 8, a);
		s.set(JAVA_FLOAT, e + 12, b);
		s.set(JAVA_FLOAT, e + 16, c);
		s.set(JAVA_FLOAT, e + 20, d);
		s.set(JAVA_INT, e + 24, flags);
		s.set(JAVA_INT, e + 28, weapon);
		LONG.setRelease(s, base + ER_HEAD, head + 1);
	}

	/** Tells Skyrim about Steve's latest physics tick (feet before and after it, with its time on Skyrim's clock). */
	public static void writeMcVisit(int flags, int teleportAck, long tickQpc, double px, double py, double pz, double cx, double cy, double cz, float tickMs, float fovDeg) {
		MemorySegment s = shm;
		if (s == null) return;
		long b = OFF_MC_VISIT;
		int seq = s.get(JAVA_INT, b);
		INT.setRelease(s, b, seq + 1);
		s.set(JAVA_INT, b + 8, flags);
		s.set(JAVA_INT, b + 12, teleportAck);
		s.set(JAVA_LONG, b + 16, tickQpc);
		s.set(JAVA_DOUBLE, b + 24, px);
		s.set(JAVA_DOUBLE, b + 32, py);
		s.set(JAVA_DOUBLE, b + 40, pz);
		s.set(JAVA_DOUBLE, b + 48, cx);
		s.set(JAVA_DOUBLE, b + 56, cy);
		s.set(JAVA_DOUBLE, b + 64, cz);
		s.set(JAVA_FLOAT, b + 72, tickMs);
		s.set(JAVA_FLOAT, b + 76, fovDeg);
		INT.setRelease(s, b, seq + 2);
	}

	public static long collisionHead() {
		MemorySegment s = shm;
		return s == null ? 0 : (long) LONG.getAcquire(s, OFF_COLLISION_RING + CR_HEAD);
	}

	public static long collisionTail() {
		MemorySegment s = shm;
		return s == null ? 0 : s.get(JAVA_LONG, OFF_COLLISION_RING + CR_TAIL);
	}

	public static void setCollisionTail(long tail) {
		MemorySegment s = shm;
		if (s != null) LONG.setRelease(s, OFF_COLLISION_RING + CR_TAIL, tail);
	}

	private static final MethodHandle QUERY_PERFORMANCE_COUNTER = Linker.nativeLinker().downcallHandle(
		SymbolLookup.libraryLookup("kernel32", Arena.global()).find("QueryPerformanceCounter").orElseThrow(), FunctionDescriptor.of(JAVA_INT, ADDRESS));
	private static final MemorySegment QPC_OUT = Arena.global().allocate(8);

	/** QueryPerformanceCounter: the clock Skyrim reads, so tick times line up across the two games. */
	public static synchronized long qpc() {
		try {
			int ok = (int) QUERY_PERFORMANCE_COUNTER.invokeExact(QPC_OUT);
			return QPC_OUT.get(JAVA_LONG, 0);
		} catch (Throwable t) {
			return 0;
		}
	}

	private static final MethodHandle QUERY_PERFORMANCE_FREQUENCY = Linker.nativeLinker().downcallHandle(
		SymbolLookup.libraryLookup("kernel32", Arena.global()).find("QueryPerformanceFrequency").orElseThrow(), FunctionDescriptor.of(JAVA_INT, ADDRESS));

	public static synchronized long qpcFrequency() {
		try {
			int ok = (int) QUERY_PERFORMANCE_FREQUENCY.invokeExact(QPC_OUT);
			return QPC_OUT.get(JAVA_LONG, 0);
		} catch (Throwable t) {
			return 1;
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
