#pragma once

#include <functional>

// Skyrim's end of the avatar link (step 5b; master design 4.4 item 1a). See AvatarLink.cpp.
namespace AvatarLink
{
	// SkyCraft's layout (MIT; third_party/skycraft.md): a batch is one texture's run of triangles.
	struct Batch
	{
		std::uint32_t texture;  // 0: Minecraft's block/item atlas (not sent yet), else a Texture id
		std::uint32_t first;    // first vertex
		std::uint32_t count;    // vertices, a multiple of 3
		std::uint32_t flags;    // bit 0: translucent
	};
	struct Vertex
	{
		float         x, y, z;  // Minecraft blocks relative to Steve's feet, Minecraft axes (Y up), facing +Z
		float         u, v;
		std::uint32_t color;  // RGBA8
		std::uint32_t light;  // Minecraft block light (low byte) and sky light (next byte), 0-15
		std::uint32_t flags;  // bit 0: cutout (alpha test)
	};
	static_assert(sizeof(Vertex) == 32);
	struct Texture
	{
		std::uint32_t             width = 0, height = 0;
		std::uint32_t             version = 0;  // changes whenever new pixels arrive for this id
		std::vector<std::uint8_t> rgba;
	};

	void Start();  // after game data loads: creates the shared memory Minecraft opens
	void Frame();  // once per frame: heartbeat, then read everything Minecraft sent
	void SetWanted(bool a_want);  // tells Minecraft whether to capture Steve (only while Skyrim shows him)
	// How Skyrim moves him and where its camera looks (headings in degrees clockwise from +Y; pitch positive down):
	// Minecraft animates his walk, crouch, head and body turn from it by its own rules (5c).
	enum MotionFlags : std::uint32_t { kSneaking = 1, kAttacking = 2, kSwimming = 4, kFirstPerson = 8 };
	void SetMotion(float a_speed, std::uint32_t a_flags, float a_lookYaw, float a_lookPitch, float a_moveYaw);
	// His body heading as Minecraft's rules turn it; false while Minecraft is not animating him from Skyrim.
	bool MinecraftBodyYaw(float& a_out);
	void CountAttack();                        // a swing started in Skyrim: Minecraft swings once

	// --- Step 5d-7a: Minecraft's terrain for the Dragonborn (docs/research/minecraft-terrain-in-skyrim.md) ---
	// Skyrim asks by changing the request number; Minecraft answers through the message ring with one start message,
	// one message per chunk section, and one end message. Little-endian, Minecraft coordinates.
	enum TerrainType : std::uint32_t
	{
		kTerrainStart = 20,    // TerrainStart
		kTerrainSection = 21,  // TerrainSection, then boxCount TerrainBox, then (link 21) u32 waterCount and waterCount TerrainBox of water
		kTerrainEnd = 22,      // u32 request, u32 sections sent
		// Step 5d-7c: after the end, while he is there, more kTerrainSection messages (new in range, or a block changed:
		// replace what is there) and kTerrainDrop for a section left far behind.
		kTerrainDrop = 23,     // TerrainDrop
	};
	struct TerrainStart
	{
		std::uint32_t request;                 // the request answered
		std::int32_t  anchorX, anchorY, anchorZ;  // block; Skyrim places everything relative to it
		double        feetX, feetY, feetZ;     // Minecraft's player now
		float         yaw;                     // Minecraft degrees
		std::uint32_t pad;
	};
	static_assert(sizeof(TerrainStart) == 48);
	struct TerrainSection
	{
		std::int32_t  sectionX, sectionY, sectionZ;  // chunk section (blocks / 16)
		std::uint32_t boxCount;
	};
	struct TerrainBox  // in sixteenths of a block, relative to the section's lowest corner; may reach past the section
	{
		std::int16_t x0, y0, z0, x1, y1, z1;
	};
	static_assert(sizeof(TerrainBox) == 12);
	struct TerrainDrop
	{
		std::int32_t sectionX, sectionY, sectionZ;
	};
	struct TerrainMessage
	{
		std::uint32_t             type;  // TerrainType
		std::vector<std::uint8_t> payload;
	};
	void RequestTerrain(std::uint32_t a_request);
	void TakeTerrain(std::vector<TerrainMessage>& a_out);  // appends what arrived since the last call (main thread)

	// --- Step 5d-7b: the Dragonborn visiting Minecraft. Skyrim's movement moves him over Minecraft's terrain; Minecraft's
	// player follows (Minecraft coordinates, feet). Written every frame while he is there; flags 0 when he leaves.
	enum DragonVisitFlag : std::uint32_t { kDragonActive = 1, kDragonStanding = 2, kDragonSneaking = 4, kDragonSprinting = 8, kDragonFirstPerson = 16, kDragonCamera = 32, kDragonMenu = 64, kDragonDead = 128 };  // 64: a Skyrim menu is open (6c-2); 128 (version 29, 6d-3): he died, Minecraft runs its death and respawn, its player must not follow him
	struct DragonVisit
	{
		std::uint32_t flags;    // DragonVisitFlag
		std::uint32_t frame;    // +1 each write
		double        x, y, z;  // his feet
		float         yaw;      // his body's heading, Minecraft degrees (0 south)
		float         pitch;    // Minecraft degrees, positive down
		float         camYaw;   // step 5d-7b2: where Skyrim's camera looks (Minecraft's camera follows), Minecraft degrees
		float         camPitch;
		std::uint32_t skyrimKeys[16];  // step 5d-7b2: bit per SDL scancode 0-511, the keys Skyrim's own controls take from Minecraft
		double        camX, camY, camZ;  // version 23 (camera parity): where Skyrim's camera is, Minecraft coordinates (with kDragonCamera)
	};
	static_assert(sizeof(DragonVisit) == 136);
	void WriteDragonVisit(const DragonVisit& a_visit);
	// Step 5d-7b2, Minecraft -> Skyrim: while Minecraft's window is in front during the visit, the keys it hands Skyrim and its
	// mouse movement (running totals, so nothing is lost between Skyrim's frames).
	struct DragonDrive
	{
		std::uint32_t driving;          // 1: play these into Skyrim
		std::uint32_t frame;            // +1 each Minecraft frame
		std::int64_t  mouseX, mouseY;   // running totals of the mouse's movement (pixels; Skyrim takes the difference)
		std::uint32_t keysHeld[16];     // bit per SDL scancode: held down now
		std::uint32_t mouseButtons;     // version 25 (6c-2): bit per mouse button held (0 left, 1 right, 2 middle, 3-7 side buttons)
		std::int32_t  wheel;            // version 25: running total of wheel notches (up positive)
	};
	static_assert(sizeof(DragonDrive) == 96);
	bool ReadDragonDrive(DragonDrive& a_out);  // false: nothing consistent to read

	// Step 6c-1 (version 24), Skyrim -> Minecraft: the Dragonborn's Skyrim interface (HUD and menus) while he visits, as a
	// picture Minecraft lays over its own (RGBA8, premultiplied alpha, rows top-down; same triple buffer as Minecraft's HUD
	// picture, OverlaySlotHeader). Flags bit 0 is never set here (rows run top-down).
	std::uint8_t* SkyUiBackSlot();  // where the next picture goes (kOverlaySlotBytes); nullptr without the link
	void          PublishSkyUi(std::uint32_t a_width, std::uint32_t a_height, std::uint64_t a_frameId);

	// Step 6d-1 (version 26), Minecraft -> Skyrim: the mobs near the visiting Dragonborn, every tick (newest only, sequence rule
	// as the visit state). Skyrim keeps an invisible stand-in for each so its own combat can hit them (McMobs.cpp).
	constexpr std::uint32_t kMaxMobs = 64;
	struct McMob
	{
		std::int32_t  id;               // Minecraft's entity id (stable while it exists)
		std::uint32_t flags;            // bit 0: hostile to players
		double        x, y, z;          // feet, Minecraft coordinates
		float         yaw;              // Minecraft degrees (body)
		float         width, height;    // blocks
		float         health, maxHealth;
		std::uint32_t pad;
		char          name[40];         // shown name, UTF-8, NUL-ended
	};
	static_assert(sizeof(McMob) == 96);
	bool ReadMobs(std::vector<McMob>& a_out);  // false: nothing consistent to read (keep the last list)

	// --- Step 5e-1: being Steve in Skyrim ---
	void SetSkyrimFront(bool a_front);  // Skyrim is (or is no longer) the front window
	void SetViewport(std::uint32_t a_width, std::uint32_t a_height);  // Skyrim's picture size: Minecraft draws its HUD at it
	bool MinecraftAlive();  // Minecraft's heartbeat is fresh
	enum McFlag : std::uint32_t { kMcScreenOpen = 1, kMcCrosshair = 2, kMcOverlayOn = 4 };
	std::uint32_t McFlags();     // what Minecraft shows (0 while it is not driven by Skyrim)
	std::uint32_t McGuiScale();  // Minecraft's GUI scale (pixels per GUI pixel)
	// Input for Minecraft (SkyCraft's event types; Minecraft plays them into its own input handlers).
	enum class InputType : std::uint16_t { kKey = 1, kMouseButton = 2, kScroll = 3, kCursor = 4, kText = 5, kReleaseAll = 6, kHurt = 7, kOpenMenu = 8, kDragonHit = 9, kDragonUse = 10, kDragonDied = 11 };
	// Version 28: his Activate key (E) as Minecraft's Use (right click): PushInput(kDragonUse, 1 held down / 0 let go).
	enum McMobFlag : std::uint32_t { kMobHostile = 1, kMobTalks = 2 };  // McMob.flags; 2 (version 28): a villager or trader
	// Step 6d-2 (version 27): the visiting Dragonborn hurt a Minecraft mob: PushInput(kDragonHit, DragonHitKind | DragonHitFlag << 4,
	// mob id, Skyrim damage x 100). Minecraft reads these while he visits (the rest of the ring only while Steve is shown).
	enum DragonHitKind : std::uint16_t { kDragonMelee = 0, kDragonProjectile = 1, kDragonMagic = 2, kDragonOther = 3 };
	enum DragonHitFlag : std::uint16_t { kDragonPowerAttack = 1, kDragonSneakAttack = 2, kDragonBash = 4 };
	// Step 6d-3 (version 29): what hurt the visiting Dragonborn in Minecraft (McEvent kEvDragonHurt, in flags) and what killed
	// him (PushInput(kDragonDied, DragonHurtKind, killer mob id or -1)); kHurtByFall only for his death (Skyrim's fall damage).
	enum DragonHurtKind : std::uint16_t { kHurtByMelee = 0, kHurtByProjectile = 1, kHurtByExplosion = 2, kHurtByFire = 3, kHurtByMagic = 4, kHurtByOther = 5, kHurtByFall = 6 };
	void PushInput(InputType a_type, std::uint16_t a_code = 0, std::int32_t a_a = 0, std::int32_t a_b = 0, std::int32_t a_c = 0);
	// Minecraft's HUD picture: RGBA8, premultiplied alpha, at most kMaxOverlayW x kMaxOverlayH.
	constexpr std::uint32_t kMaxOverlayW = 3840, kMaxOverlayH = 2160;
	constexpr std::uint64_t kOverlaySlotBytes = std::uint64_t(kMaxOverlayW) * kMaxOverlayH * 4;
	struct OverlaySlotHeader
	{
		std::uint32_t width, height;
		std::uint32_t flags;  // bit 0: rows run bottom-up
		std::uint32_t pad;
		std::uint64_t frameId;
	};
	// Controls follow the character: Minecraft's keys (SDL scancodes) for its movement controls, and every key it binds.
	enum McBind : int { kBindForward, kBindBack, kBindLeft, kBindRight, kBindJump, kBindSneak, kBindSprint, kBindPerspective };
	std::uint32_t McBinding(McBind a_action);  // 0 when not on the keyboard
	bool          McBinds(std::uint32_t a_sdl);  // Minecraft uses this key for something
	std::uint32_t SkyrimMenuSeq();               // changes when Minecraft's "Skyrim menu" button is pressed
	enum McOption : std::uint32_t { kOptToggleSneak = 1, kOptToggleSprint = 2 };
	std::uint32_t McOptions();  // McOption bits: Minecraft's sneak and sprint settings
	// A newer picture than last time: points at it (valid until the next call). False: keep the last one.
	bool AcquireOverlay(const OverlaySlotHeader*& a_header, const std::uint8_t*& a_pixels);

	// --- Step 5e-4: Minecraft movement (SkyCraft's SkyState, McState and collision ring, trimmed) ---
	// Skyrim -> Minecraft, every frame. Coordinates are Minecraft's (McSpace.h).
	enum SkyVisitFlag : std::uint32_t { kSkyInGame = 1, kSkyLoading = 2 };
	struct SkyVisit
	{
		std::uint32_t flags;           // SkyVisitFlag
		std::uint32_t worldId;         // exterior worldspace or interior cell
		std::uint32_t collisionEpoch;  // changes when Minecraft must drop all of Skyrim's collision (new world)
		std::uint32_t teleportSeq;     // changes when Minecraft must put Steve at x, y, z
		double        x, y, z;         // Skyrim's player's feet
		float         yaw, pitch;      // Minecraft degrees, for the teleport
		std::uint32_t groundMaterial;  // step 5e-3: what Steve stands on, as a SteveGround::Material (Minecraft's footsteps)
		std::uint32_t pad;
	};
	void WriteSkyVisit(const SkyVisit& a_visit);
	// Minecraft -> Skyrim: his physics ticks (20 a second), so Skyrim can interpolate them on its own frame clock.
	enum McVisitFlag : std::uint32_t { kMcWantsToMove = 1, kMcOnGround = 2, kMcSneaking = 4, kMcSprinting = 8, kMcSwimming = 16 };
	struct McVisit
	{
		std::uint32_t flags;        // McVisitFlag; kMcWantsToMove: Minecraft is ready to move Steve (on a trip, Steve shown)
		std::uint32_t teleportAck;  // the SkyVisit::teleportSeq it has carried out (and found ground at)
		std::int64_t  tickQpc;      // QueryPerformanceCounter when the latest tick happened
		double        prevX, prevY, prevZ;  // feet at the tick before
		double        curX, curY, curZ;     // feet at the latest tick
		float         tickMs;               // milliseconds per tick (50)
		float         fovDeg;               // Minecraft's vertical field of view now (its setting times its sprint and speed modifier)
	};
	bool ReadMcVisit(McVisit& a_out);  // false: nothing consistent to read (or no Minecraft)
	// Skyrim's water (lakes, rivers, the sea) over the block columns around Steve, so Minecraft swims in it (SkyCraft's
	// WaterGrid). surface[z * size + x]: Minecraft y of the water surface over column (originX + x, originZ + z).
	constexpr int   kWaterGridSize = 16;
	constexpr float kNoWater = -1.0e30f;
	struct WaterGrid
	{
		std::int32_t  originX, originZ;
		std::uint32_t worldId, pad;
		float         surface[kWaterGridSize * kWaterGridSize];
	};
	void WriteWaterGrid(const WaterGrid& a_grid);
	// Collision ring (Skyrim -> Minecraft): SkyCraft's ColType messages. False: the ring is full right now.
	enum ColType : std::uint32_t { kColPad = 0, kColClear = 1, kColTris = 3 };
	bool WriteCollision(ColType a_type, const void* a_payload, std::uint32_t a_bytes);

	// --- Step 5e-2: combat (SkyCraft's ActorRecord and McEvent) ---
	// Skyrim's people near Steve, so Minecraft can place a hittable stand-in for each.
	constexpr std::uint32_t kMaxActors = 128;
	enum ActorFlag : std::uint32_t { kActorHostile = 1, kActorDead = 2, kActorEssential = 4, kActorInCombat = 8 };
	struct ActorRecord
	{
		std::uint32_t formId;
		std::uint32_t flags;          // ActorFlag
		float         x, y, z;        // feet, Minecraft coordinates
		float         yaw;            // Minecraft degrees
		float         width, height;  // blocks
		float         healthFrac;     // 0..1
		std::uint16_t level, pad;
		char          name[24];  // display name, UTF-8, NUL-terminated (cut short if longer)
	};
	static_assert(sizeof(ActorRecord) == 64);
	void WriteActors(const ActorRecord* a_records, std::uint32_t a_count);
	// What Minecraft's combat did (Minecraft -> Skyrim).
	enum McEventType : std::uint32_t
	{
		kEvHitActor = 1,     // formId was hit: a = Minecraft damage after all its rules, b, c = push direction x, z (Minecraft),
		                     // d = push strength, flags = HitFlag, weapon = HitWeapon
		kEvVisitorDied = 2,  // Steve's Minecraft health ran out while in Skyrim: formId = who killed him (0: no one)
		// Step 6d-3 (version 29), the visiting Dragonborn in Minecraft:
		kEvDragonHurt = 3,       // a Minecraft mob or block hurt him: formId = attacker's mob id (0xFFFFFFFF: none), a = Minecraft
		                         // damage (after Minecraft's cooldown and difficulty, before armour), flags = DragonHurtKind
		kEvDragonRespawned = 4,  // after his death, Minecraft's player lives again: a, b, c = its feet (Minecraft coordinates)
	};
	enum HitFlag : std::uint32_t { kHitCritical = 1, kHitProjectile = 2, kHitSweep = 4, kHitFire = 8 };
	enum HitWeapon : std::uint32_t { kWeaponUnarmed = 0, kWeaponBlade = 1, kWeaponAxe = 2, kWeaponBlunt = 3, kWeaponPierce = 4, kWeaponArrow = 5 };
	struct McEvent
	{
		std::uint32_t type, formId;
		float         a, b, c, d;
		std::uint32_t flags, weapon;
	};
	static_assert(sizeof(McEvent) == 32);
	bool PopEvent(McEvent& a_out);  // false: nothing waiting
	// Skyrim hit Steve: PushInput(kHurt, HurtKind, Skyrim damage x 100, attacker form id, HurtFlag bits).
	enum HurtKind : std::uint16_t { kHurtMelee = 0, kHurtProjectile = 1, kHurtMagic = 2, kHurtOther = 3 };
	enum HurtFlag : std::int32_t { kHurtBlockedInSkyrim = 1, kHurtPowerAttack = 2 };

	// Steve's first-person hand this frame (Minecraft view space), under the link's lock.
	void WithHand(const std::function<void(const std::vector<Batch>&, const std::vector<Vertex>&,
			const std::unordered_map<std::uint32_t, Texture>&)>& a_use);

	// --- Step 5d-3: pose stream (protocol/avatar-link.md section 6), Skyrim -> Minecraft, newest only ---
	constexpr std::uint32_t kMaxPoseBones = 256, kPoseNameBytes = 64;
	struct PoseBone
	{
		float tx, ty, tz;      // model space (relative to the character's root, facing +Z), glTF axes, metres
		float qx, qy, qz, qw;  // rotation
		float scale;
	};
	static_assert(sizeof(PoseBone) == 32);
	bool PoseWanted();  // Minecraft draws the Dragonborn from our pose and its heartbeat is fresh
	// a_names: the bone names, given only when a_skeletonVersion changed (nullptr keeps the ones already written).
	// Since version 22 (step 5d-6a): with the live appearance file Skyrim exported (revision 0 and "" while there is none).
	void WritePose(std::uint32_t a_skeletonVersion, const std::vector<std::string>* a_names, const PoseBone* a_bones,
		std::uint32_t a_count, std::uint32_t a_frame, double a_time, std::uint32_t a_appearanceRevision, const std::string& a_appearancePath);

	// --- Step 5d-5: Steve's pose from Minecraft (same format, the other direction) ---
	struct McPose
	{
		std::uint32_t            skeletonVersion = 0;  // 0: none read yet
		std::uint32_t            frame = 0;
		std::uint32_t            appearanceRevision = 0;
		std::uint32_t            overlay = 0;          // version 15: 1 Minecraft's red hurt flash, 2 its white flash
		std::string              appearancePath;       // the appearance file (.glb) this pose belongs to
		std::vector<std::string> names;                // refreshed when skeletonVersion changes
		std::vector<PoseBone>    bones;
	};
	// Copies Minecraft's newest complete pose into a_into; false if there is none or it was being written.
	bool ReadMcPose(McPose& a_into);
}
