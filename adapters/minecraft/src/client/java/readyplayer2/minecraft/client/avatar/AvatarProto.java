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
	public static final int VERSION = 29;  // 29: the Dragonborn hurt and killed here: EV_DRAGON_HURT, EV_DRAGON_RESPAWNED, IN_DRAGON_DIED, DV_DEAD (6d-3); 28: IN_DRAGON_USE, MOB_TALKS (6d-2 polish); 27: IN_DRAGON_HIT, his hits on our mobs, Skyrim -> us (6d-2); 26: the mob table, us -> Skyrim (6d-1); 25: our mouse buttons and wheel in the drive, DV_MENU (6c-2); 24: the Dragonborn's Skyrim interface picture, Skyrim -> us (6c-1); 23: the visit carries Skyrim's camera position, slot 0x200, drive at +0x100 (camera parity); 22: Skyrim's pose carries its live appearance file (5d-6a); 21: water boxes after each terrain section's boxes (5d-8b); 20: terrain kept up, REN_TERRAIN_DROP (5d-7c); 19: our keys and mouse for the Dragonborn (5d-7b2); 18: the Dragonborn's place for our player (5d-7b); 17: terrain (5d-7a)

	// Header at 0: magic, version, skyrimPid, mcPid (u32 each), skyrimHeartbeatMs, mcHeartbeatMs (u64),
	// wantAvatar (u32: 1 while Skyrim shows Steve; Minecraft captures him only then), speed (float: Skyrim units per
	// second, horizontal), motionFlags (u32, bit 0: sneaking, bit 1: attacking, bit 2: swimming, bit 3: first person), lookYaw, lookPitch, moveYaw (floats, degrees; headings
	// clockwise from Skyrim north, pitch positive down): how Skyrim moves him and where its camera looks (step 5c);
	// mcBodyYaw (float) and mcBodyValid (u32): written by Minecraft, his body heading by Minecraft's rules.
	public static final long H_MAGIC = 0, H_VERSION = 4, H_SKYRIM_PID = 8, H_MC_PID = 12, H_SKYRIM_HEARTBEAT = 16, H_MC_HEARTBEAT = 24, H_WANT_AVATAR = 32, H_SPEED = 36, H_MOTION_FLAGS = 40,
		H_LOOK_YAW = 44, H_LOOK_PITCH = 48, H_MOVE_YAW = 52, H_MC_BODY_YAW = 56, H_MC_BODY_VALID = 60,
		// attackCount (u32: +1 for each swing Skyrim starts); wantPose (u32, step 5d-3, written by Minecraft: 1 while it draws the
		// Dragonborn from Skyrim's pose stream); terrainRequest (u32, step 5d-7a, written by Skyrim: changes when it wants the
		// terrain around our player, see REN_TERRAIN_*; 0: none)
		H_ATTACK_COUNT = 64, H_WANT_POSE = 68, H_TERRAIN_REQUEST = 72,
		// Step 5e-1. skyrimFront (u32: 1 while Skyrim is the front window), viewportW/H (u32: Skyrim's picture size);
		// written by Minecraft: mcFlags (u32, MC_*), mcGuiScale (u32)
		H_SKYRIM_FRONT = 76, H_VIEWPORT_W = 80, H_VIEWPORT_H = 84, H_MC_FLAGS = 88, H_MC_GUI_SCALE = 92;
	// Controls follow the character (owner, November 15): Minecraft's key for each movement control (u32 SDL scancode, 0 when
	// not on the keyboard), a 512-bit map of every keyboard key Minecraft has bound, and skyrimMenuSeq (+1: open Skyrim's menu).
	public static final long H_BIND_ACTIONS = 0x60, H_BIND_MAP = 0x80, H_SKYRIM_MENU_SEQ = 0xC0, H_MC_OPTIONS = 0xC4;
	public static final int OPT_TOGGLE_SNEAK = 1, OPT_TOGGLE_SPRINT = 2;  // Minecraft's "Sneak: Toggle" and "Sprint: Toggle" settings
	public static final int BIND_FORWARD = 0, BIND_BACK = 1, BIND_LEFT = 2, BIND_RIGHT = 3, BIND_JUMP = 4, BIND_SNEAK = 5, BIND_SPRINT = 6, BIND_PERSPECTIVE = 7;
	public static final int MC_SCREEN_OPEN = 1, MC_CROSSHAIR = 2, MC_OVERLAY_ON = 4;

	// Render ring (Minecraft produces, Skyrim consumes): head (u64, bytes written) at +0, tail (u64,
	// bytes consumed) at +0x40, data from +0x80. Each message starts 8-byte aligned with
	// {u32 type, u32 payloadBytes}; REN_PAD means "skip to the start of the ring".
	public static final long OFF_RENDER_RING = 0x100;
	public static final long RR_HEAD = 0x00, RR_TAIL = 0x40, RR_DATA = 0x80;
	public static final long RENDER_RING_BYTES = 64L << 20;  // like SkyCraft: one message (the atlas) may use half
	public static final long RR_DATA_BYTES = RENDER_RING_BYTES - RR_DATA;

	// Input ring (step 5e-1; Skyrim produces, Minecraft consumes; SkyCraft's layout): head (u64) at +0, tail (u64)
	// at +0x40, then INPUT_ENTRIES entries of 16 bytes {u16 type, u16 code, i32 a, b, c}.
	public static final long OFF_INPUT_RING = OFF_RENDER_RING + RENDER_RING_BYTES;
	public static final long IR_HEAD = 0x00, IR_TAIL = 0x40, IR_DATA = 0x80;
	public static final int INPUT_ENTRIES = 4096;
	public static final int IN_KEY = 1;           // code: SDL scancode; a: 1 down, 0 up
	public static final int IN_MOUSE_BUTTON = 2;  // code: SDL button (1 left, 2 middle, 3 right, 4, 5); a: 1 down, 0 up
	public static final int IN_SCROLL = 3;        // a: wheel notches x 120 (positive up)
	public static final int IN_CURSOR = 4;        // a, b: cursor position in overlay pixels
	public static final int IN_TEXT = 5;          // a: Unicode code point
	public static final int IN_RELEASE_ALL = 6;   // let go of every key and button
	public static final int IN_HURT = 7;          // Skyrim hit Steve (5e-2): code: HURT_* kind; a: Skyrim damage x 100; b: attacker form id; c: HURT_FLAG_*
	public static final int IN_OPEN_MENU = 8;     // open Minecraft's pause menu
	public static final int IN_DRAGON_HIT = 9;    // the visiting Dragonborn hurt a mob (6d-2): code: DRAGON_* kind | DRAGON_FLAG_* << 4; a: mob id; b: Skyrim damage x 100
	public static final int IN_DRAGON_USE = 10;   // his Activate key as our Use (6d-2 polish, version 28): code: 1 held down, 0 let go
	public static final int IN_DRAGON_DIED = 11;  // his Skyrim health ran out (6d-3, version 29): code: HURT_BY_* cause; a: killer mob id (-1: none)
	public static final int DRAGON_MELEE = 0, DRAGON_PROJECTILE = 1, DRAGON_MAGIC = 2, DRAGON_OTHER = 3;
	public static final int DRAGON_FLAG_POWER_ATTACK = 1, DRAGON_FLAG_SNEAK_ATTACK = 2, DRAGON_FLAG_BASH = 4;

	// HUD overlay (step 5e-1; SkyCraft's triple buffer): control word at OFF_OVERLAY_CTL (bits 0-1: the middle slot,
	// bit 2: it holds an unread frame), frames published (u64) at +8; slot headers {u32 width, height, flags (bit 0:
	// rows bottom-up), pad; u64 frameId} of 0x40 bytes from +0x40; then three slots of RGBA8 pixels (premultiplied).
	public static final long OFF_OVERLAY_CTL = OFF_INPUT_RING + 0x20000;
	public static final long OC_STATE = 0, OC_FRAMES = 8, OC_SLOT_HEADERS = 0x40, SLOT_HEADER_BYTES = 0x40;
	public static final int OVERLAY_DIRTY = 4;
	public static final int MAX_OVERLAY_W = 3840, MAX_OVERLAY_H = 2160;
	public static final long OVERLAY_SLOT_BYTES = (long) MAX_OVERLAY_W * MAX_OVERLAY_H * 4;
	public static final long OFF_OVERLAY_PIXELS = OFF_OVERLAY_CTL + 0x1000;

	// Step 5e-4, Minecraft movement (SkyCraft's SkyState, McState and collision ring, trimmed). Each state is led by a
	// u32 sequence number (odd while being written), its fields from +8. Skyrim's at OFF_SKY_VISIT: flags (SKY_*),
	// worldId, collisionEpoch, teleportSeq (u32), x, y, z (doubles: its player's feet, Minecraft coords), yaw, pitch.
	// Then groundMaterial (u32, step 5e-3, at +56): what Steve stands on, as a SkyrimGround kind (Minecraft footsteps).
	// Ours at OFF_MC_VISIT: flags (MCV_*), teleportAck (u32), tickQpc (i64), prevX..Z, curX..Z (doubles), tickMs, fovDeg (floats).
	public static final long OFF_VISIT = OFF_OVERLAY_PIXELS + 3 * OVERLAY_SLOT_BYTES;
	public static final long OFF_SKY_VISIT = OFF_VISIT, OFF_MC_VISIT = OFF_VISIT + 0x100;
	// Skyrim's water around Steve at OFF_WATER_GRID (same sequence rule): originX, originZ (i32), worldId, pad (u32), then
	// WATER_GRID_SIZE squared floats [z * size + x]: Minecraft y of the water surface over that column, NO_WATER where none.
	public static final long OFF_WATER_GRID = OFF_VISIT + 0x200;
	public static final int WATER_GRID_SIZE = 16;
	public static final float NO_WATER = -1.0e30F;
	public static final int SKY_IN_GAME = 1, SKY_LOADING = 2;
	public static final int MCV_WANTS_TO_MOVE = 1, MCV_ON_GROUND = 2, MCV_SNEAKING = 4, MCV_SPRINTING = 8, MCV_SWIMMING = 16;
	// Collision ring (Skyrim produces): head (u64) at +0, tail at +0x40, data from +0x80; messages as in the render ring.
	public static final long OFF_COLLISION_RING = OFF_VISIT + 0x1000;
	public static final long COLLISION_RING_BYTES = 32L << 20;
	public static final long CR_HEAD = 0x00, CR_TAIL = 0x40, CR_DATA = 0x80, CR_DATA_BYTES = COLLISION_RING_BYTES - CR_DATA;
	public static final int COL_PAD = 0, COL_CLEAR = 1, COL_TRIS = 3;  // COL_TRIS: region header (32 bytes) + 40-byte triangles
	public static final int TRI_STAIR_HELPER = 1;
	// Step 5e-2, combat (SkyCraft's actor table and event ring). Actor table (Skyrim produces; same sequence rule): u32 seq,
	// u32 count, then from +0x40 up to MAX_ACTORS records of 64 bytes {u32 formId, flags (ACTOR_*); float x, y, z (feet),
	// yaw (Minecraft degrees), width, height (blocks), healthFrac; u16 level, pad; char name[24] (UTF-8, NUL-ended)}.
	public static final long OFF_ACTOR_TABLE = OFF_COLLISION_RING + COLLISION_RING_BYTES;
	public static final long ACTOR_TABLE_BYTES = 0x4000, AT_COUNT = 4, AT_RECORDS = 0x40, ACTOR_RECORD_BYTES = 64;
	public static final int MAX_ACTORS = 128;
	public static final int ACTOR_HOSTILE = 1, ACTOR_DEAD = 2, ACTOR_ESSENTIAL = 4, ACTOR_IN_COMBAT = 8;
	// Event ring (Minecraft produces): head (u64) at +0, tail at +0x40, EVENT_ENTRIES events of 32 bytes from +0x80:
	// {u32 type, formId; float a, b, c, d; u32 flags, weapon}.
	public static final long OFF_EVENT_RING = OFF_ACTOR_TABLE + ACTOR_TABLE_BYTES;
	public static final long EVENT_RING_BYTES = 0x3000, ER_HEAD = 0x00, ER_TAIL = 0x40, ER_DATA = 0x80, EVENT_BYTES = 32;
	public static final int EVENT_ENTRIES = 256;
	public static final int EV_HIT_ACTOR = 1;      // formId; a: Minecraft damage; b, c: push direction x, z; d: push strength; flags, weapon
	public static final int EV_VISITOR_DIED = 2;   // formId: who killed Steve (0: no one)
	public static final int EV_DRAGON_HURT = 3;       // 6d-3: something here hurt the visiting Dragonborn: formId: attacker mob id (-1: none); a: our damage; flags: HURT_BY_*
	public static final int EV_DRAGON_RESPAWNED = 4;  // 6d-3: after his death our player lives again: a, b, c: its feet
	/** What hurt or killed him (adapters/skyrim/src/AvatarLink.h, DragonHurtKind); FALL only for his death (Skyrim's fall damage). */
	public static final int HURT_BY_MELEE = 0, HURT_BY_PROJECTILE = 1, HURT_BY_EXPLOSION = 2, HURT_BY_FIRE = 3, HURT_BY_MAGIC = 4, HURT_BY_OTHER = 5, HURT_BY_FALL = 6;
	// Step 5d-3, pose stream (protocol/avatar-link.md section 6; Skyrim produces, newest only, same sequence rule): u32 seq,
	// u32 skeletonVersion (changes when the bone list changes), u32 boneCount, u32 frame, f64 time (seconds); bone names
	// from +0x40 (POSE_NAME_BYTES each, UTF-8, NUL-ended); bones from +0x4040: translation x, y, z, rotation quaternion
	// x, y, z, w, uniform scale (floats), in the character's model space with glTF axes and metres.
	// Since version 22 (step 5d-6a) Skyrim's pose also carries its live appearance file at POSE_APPEARANCE and POSE_PATH
	// (revision 0 and an empty path while it has none), as Steve's pose does (OFF_MC_POSE).
	public static final long OFF_POSE = OFF_EVENT_RING + EVENT_RING_BYTES;
	public static final long POSE_SKELETON_VERSION = 4, POSE_BONE_COUNT = 8, POSE_FRAME = 12, POSE_TIME = 16, POSE_NAMES = 0x40, POSE_BONES = 0x4040;
	public static final int MAX_POSE_BONES = 256, POSE_NAME_BYTES = 64, POSE_BONE_BYTES = 32;
	public static final long POSE_BYTES = 0x8000;
	// Step 5d-5, Steve's pose (Minecraft produces, Skyrim reads; same layout as OFF_POSE), plus at +POSE_APPEARANCE: u32
	// appearance revision, u32 overlay flags (version 15, step 5d-5b: OVERLAY_HURT, Minecraft's red hurt flash; OVERLAY_WHITE,
	// its white flash), then the appearance file's path (UTF-8, NUL-ended, at most POSE_PATH_BYTES - 1 bytes).
	public static final long OFF_MC_POSE = OFF_POSE + POSE_BYTES;
	public static final long POSE_APPEARANCE = 0x6040, POSE_OVERLAY = 0x6044, POSE_PATH = 0x6048;
	public static final int OVERLAY_HURT = 1, OVERLAY_WHITE = 2;
	public static final int POSE_PATH_BYTES = 1024;
	// Step 5d-7b, the Dragonborn visiting Minecraft (Skyrim produces, newest only, same sequence rule; fields from +8): flags
	// (DV_*), frame (u32), x, y, z (f64: his feet, Minecraft coordinates), yaw, pitch (f32, Minecraft degrees: his body), and
	// since 5d-7b2 camYaw, camPitch (f32: where Skyrim's camera looks; our camera follows) and skyrimKeys (16 x u32: bit per
	// SDL scancode, the keys Skyrim's own movement controls take from us). Our player follows.
	public static final long OFF_DRAGON_VISIT = OFF_MC_POSE + POSE_BYTES, DRAGON_VISIT_BYTES = 0x200;  // 0x200 since version 23
	public static final int DV_ACTIVE = 1, DV_STANDING = 2, DV_SNEAKING = 4, DV_SPRINTING = 8, DV_FIRST_PERSON = 16, DV_CAMERA = 32, DV_MENU = 64, DV_DEAD = 128;  // 64: a Skyrim menu is open (6c-2): every key and click is Skyrim's; 128 (6d-3): he died, our death and respawn run, our player does not follow him
	// Version 23 (camera parity): with DV_CAMERA, camX, camY, camZ (f64, Minecraft coordinates) at +120: where Skyrim's camera is.

	// Step 5d-7b2, ours for Skyrim at OFF_DRAGON_DRIVE (same sequence rule, fields from +8): driving (u32, 1 while our window
	// drives him), frame (u32), mouseX, mouseY (i64 running totals of mouse movement), keysHeld (16 x u32, SDL bits).
	// Version 25 (6c-2): then mouseButtons (u32, bit per button held: 0 left, 1 right, 2 middle) and wheel (i32 running total of notches, up positive).
	public static final long OFF_DRAGON_DRIVE = OFF_DRAGON_VISIT + 0x100;  // +0x100 since version 23 (was +0x80)
	// Step 6c-1 (version 24), Skyrim produces, we read: the Dragonborn's Skyrim interface (HUD and menus) while he visits, the same
	// triple buffer as the HUD overlay (control word, frames at +8, slot headers from +0x40, then three RGBA8 slots, premultiplied,
	// rows top-down) in the other direction. Skyrim's back slot starts at 1, our front at 2.
	public static final long OFF_SKY_UI_CTL = (OFF_DRAGON_VISIT + DRAGON_VISIT_BYTES + 0xFFF) & ~0xFFFL;
	public static final long OFF_SKY_UI_PIXELS = OFF_SKY_UI_CTL + 0x1000;
	// Step 6d-1 (version 26), ours for Skyrim: the mobs near the visiting Dragonborn, every tick (sequence rule as the visit state):
	// u32 sequence, u32 count, u32 frame, then records of MOB_BYTES from +0x40: i32 id, u32 flags (MOB_HOSTILE), f64 x, y, z (feet),
	// f32 yaw, width, height, health, maxHealth, u32 pad, 40 bytes of name (UTF-8, NUL-ended).
	public static final long OFF_MOBS = OFF_SKY_UI_PIXELS + 3 * OVERLAY_SLOT_BYTES, MOB_TABLE_BYTES = 0x4000;
	public static final int MOB_BYTES = 96, MAX_MOBS = 64, MOB_HOSTILE = 1, MOB_TALKS = 2;  // MOB_TALKS (28): a villager or trader
	public static final long MAPPING_BYTES = OFF_MOBS + MOB_TABLE_BYTES;

	public static final int REN_PAD = 0;
	public static final int REN_ATLAS = 1;    // u32 width, height + RGBA8 pixels (the block and item atlas, texture 0)
	public static final int REN_TEXTURE = 4;  // u32 id, width, height, pad + RGBA8 pixels
	// 5 was Steve's body as triangles (REN_AVATAR), retired in 5d-5c: his body goes by the pose stream and appearance file.
	public static final int REN_SCENE = 6;    // unused here
	public static final int REN_RAGDOLL = 9;  // unused here
	// The first-person arm and held item, in Minecraft view space (ours): u32 batchCount, vertexCount + batches
	// (u32 texture, first, count, flags) + vertices.
	public static final int REN_HAND = 10;
	public static final int REN_VERTEX_BYTES = 32;  // float x, y, z, u, v; u32 rgba, light, flags
	// Step 5d-7a, Minecraft's terrain for the Dragonborn (answer to H_TERRAIN_REQUEST; docs/research/minecraft-terrain-in-skyrim.md):
	// REN_TERRAIN_START {u32 request; i32 anchorX, anchorY, anchorZ (blocks); f64 feetX, feetY, feetZ; f32 yaw; u32 pad} (48 bytes),
	// then one REN_TERRAIN_SECTION per chunk section {i32 sectionX, sectionY, sectionZ; u32 boxCount} + boxCount boxes
	// {i16 x0, y0, z0, x1, y1, z1} in sixteenths of a block relative to the section's lowest corner, then (since 21, 5d-8b) u32
	// waterCount + waterCount water boxes in the same format (bottom of the water up to its real surface), then
	// REN_TERRAIN_END {u32 request, u32 sections}.
	// Step 5d-7c: after the answer, while he is there, more REN_TERRAIN_SECTION messages (a section new in range, or sent again
	// because a block changed: Skyrim replaces what it had), and REN_TERRAIN_DROP {i32 sectionX, sectionY, sectionZ} for a
	// section left far behind.
	public static final int REN_TERRAIN_START = 20, REN_TERRAIN_SECTION = 21, REN_TERRAIN_END = 22, REN_TERRAIN_DROP = 23;

	public static final int PART_HEAD = 1, PART_BODY = 2, PART_RIGHT_ARM = 3, PART_LEFT_ARM = 4, PART_RIGHT_LEG = 5, PART_LEFT_LEG = 6;
}
