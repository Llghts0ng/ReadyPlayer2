package readyplayer2.minecraft.client.avatar;

/**
 * Layout of the avatar link's shared memory (step 5b). Skyrim's side mirrors it in
 * adapters/skyrim/src/AvatarLink.cpp; change both together and bump VERSION. Message types and the
 * vertex layout follow SkyCraft's protocol (MIT; third_party/skycraft.md), so its renderer code fits.
 * Little-endian. Skyrim creates the mapping; Minecraft opens it.
 */
public final class AvatarProto {
	private AvatarProto() {}

	public static final String MAPPING_NAME = "Local\\ReadyPlayer2_Avatar_v1";
	public static final int MAGIC = 0x41325052;  // "RP2A"
	public static final int VERSION = 6;

	// Header at 0: magic, version, skyrimPid, mcPid (u32 each), skyrimHeartbeatMs, mcHeartbeatMs (u64),
	// wantAvatar (u32: 1 while Skyrim shows Steve; Minecraft captures him only then), speed (float: Skyrim units per
	// second, horizontal), motionFlags (u32, bit 0: sneaking, bit 1: attacking, bit 2: swimming, bit 3: first person), lookYaw, lookPitch, moveYaw (floats, degrees; headings
	// clockwise from Skyrim north, pitch positive down): how Skyrim moves him and where its camera looks (step 5c);
	// mcBodyYaw (float) and mcBodyValid (u32): written by Minecraft, his body heading by Minecraft's rules.
	public static final long H_MAGIC = 0, H_VERSION = 4, H_SKYRIM_PID = 8, H_MC_PID = 12, H_SKYRIM_HEARTBEAT = 16, H_MC_HEARTBEAT = 24, H_WANT_AVATAR = 32, H_SPEED = 36, H_MOTION_FLAGS = 40,
		H_LOOK_YAW = 44, H_LOOK_PITCH = 48, H_MOVE_YAW = 52, H_MC_BODY_YAW = 56, H_MC_BODY_VALID = 60,
		// attackCount (u32: +1 for each swing Skyrim starts), hotbarSeq (u32: +1 for each hotbar key), hotbarSlot (u32, 0-8)
		H_ATTACK_COUNT = 64, H_HOTBAR_SEQ = 68, H_HOTBAR_SLOT = 72;

	// Render ring (Minecraft produces, Skyrim consumes): head (u64, bytes written) at +0, tail (u64,
	// bytes consumed) at +0x40, data from +0x80. Each message starts 8-byte aligned with
	// {u32 type, u32 payloadBytes}; REN_PAD means "skip to the start of the ring".
	public static final long OFF_RENDER_RING = 0x100;
	public static final long RR_HEAD = 0x00, RR_TAIL = 0x40, RR_DATA = 0x80;
	public static final long RENDER_RING_BYTES = 64L << 20;  // like SkyCraft: one message (the atlas) may use half
	public static final long RR_DATA_BYTES = RENDER_RING_BYTES - RR_DATA;
	public static final long MAPPING_BYTES = OFF_RENDER_RING + RENDER_RING_BYTES;

	public static final int REN_PAD = 0;
	public static final int REN_ATLAS = 1;    // u32 width, height + RGBA8 pixels (not sent yet)
	public static final int REN_TEXTURE = 4;  // u32 id, width, height, pad + RGBA8 pixels
	public static final int REN_AVATAR = 5;   // u32 batchCount, vertexCount + batches (u32 texture, first, count, flags) + vertices
	public static final int REN_SCENE = 6;    // unused here
	public static final int REN_RAGDOLL = 9;  // unused here
	public static final int REN_HAND = 10;    // like REN_AVATAR: the first-person arm and held item, in Minecraft view space (ours)
	public static final int REN_VERTEX_BYTES = 32;  // float x, y, z, u, v; u32 rgba, light, flags

	public static final int PART_HEAD = 1, PART_BODY = 2, PART_RIGHT_ARM = 3, PART_LEFT_ARM = 4, PART_RIGHT_LEG = 5, PART_LEFT_LEG = 6;
}
