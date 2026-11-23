// Skyrim's end of the avatar link (step 5b; master design 4.4 item 1a; docs/research/avatar-rendering.md).
//
// Steve's body comes by the shared method (appearance file plus pose, GltfAvatar.cpp; step 5d-5). The message ring
// still carries his first-person arm and held item as triangles with their textures (geometry streaming, adapted
// from SkyCraft (MIT, third_party/skycraft.md), whose message layout this follows), until first person moves to the
// shared method too. Streaming of the body was removed in step 5d-5c (link version 16).
//
// Shared memory "Local\ReadyPlayer2_Avatar_v1", created here, opened by the Minecraft mod. The layout is
// mirrored in adapters/minecraft/.../avatar/AvatarProto.java; change both together.

#include "AvatarLink.h"

namespace AvatarLink
{
	namespace
	{
		constexpr wchar_t       kMappingName[] = L"Local\\ReadyPlayer2_Avatar_v1";
		constexpr std::uint32_t kMagic = 0x41325052;  // "RP2A"
		constexpr std::uint32_t kVersion = 29;  // 29: the Dragonborn hurt and killed in Minecraft: kEvDragonHurt, kEvDragonRespawned, kDragonDied, kDragonDead (6d-3); 28: kDragonUse, his Activate as Minecraft's Use; mob flag 2, villagers (6d-2 polish); 27: kDragonHit in the input ring, his hits on Minecraft mobs (6d-2); 26: the mob table, Minecraft -> Skyrim (6d-1); 25: mouse buttons and wheel in the drive, kDragonMenu (6c-2); 24: the Dragonborn's Skyrim interface picture, Skyrim -> Minecraft (6c-1); 23: the visit carries Skyrim's camera position; its slot 0x200, drive at +0x100 (camera parity); 22: the Dragonborn's live appearance file with his pose (5d-6a); 21: water boxes after each terrain section's boxes (5d-8b); 20: terrain kept up as he walks, kTerrainDrop (5d-7c); 19: Minecraft's keys and mouse for the Dragonborn (5d-7b2); 18: the Dragonborn's place for Minecraft's player (5d-7b); 17: terrain

		// Mirrored in AvatarProto.java. Headings in degrees clockwise from Skyrim's +Y (north).
		struct Header
		{
			std::uint32_t magic, version, skyrimPid, mcPid;
			std::uint64_t skyrimHeartbeatMs, mcHeartbeatMs;
			std::uint32_t wantAvatar;   // 1 while Skyrim shows Steve: only then does Minecraft capture him
			float         speed;        // how fast Skyrim moves him, horizontally (Skyrim units per second)
			std::uint32_t motionFlags;  // bit 0: sneaking; bit 1: attacking; bit 2: swimming; bit 3: first person
			float         lookYaw;      // where Skyrim's camera looks (heading)
			float         lookPitch;    // and up or down (degrees, positive down)
			float         moveYaw;      // the direction he last moved in (heading)
			float         mcBodyYaw;    // Minecraft -> Skyrim: his body heading by Minecraft's rules
			std::uint32_t mcBodyValid;  // Minecraft -> Skyrim: 1 while mcBodyYaw is in use
			std::uint32_t attackCount;  // +1 for each swing Skyrim starts (Minecraft swings once per new count)
			std::uint32_t wantPose;     // Minecraft -> Skyrim (step 5d-3): 1 while it draws the Dragonborn from our pose stream
			std::uint32_t terrainRequest;  // step 5d-7a, Skyrim -> Minecraft: changes to ask for its terrain around its player (0: none)
			// Step 5e-1, being Steve in Skyrim
			std::uint32_t skyrimFront;  // 1 while Skyrim is the front window
			std::uint32_t viewportW, viewportH;  // Skyrim's picture size
			std::uint32_t mcFlags;      // Minecraft -> Skyrim: McFlags
			std::uint32_t mcGuiScale;   // Minecraft -> Skyrim: its GUI scale
			// Controls follow the character (owner, November 15, 2026); Minecraft -> Skyrim
			std::uint32_t bindActions[8];  // Minecraft's key (SDL scancode, 0: not a key) per McBind
			std::uint32_t bindMap[16];     // bit per SDL scancode 0-511: Minecraft has this key bound
			std::uint32_t skyrimMenuSeq;   // +1: open Skyrim's menu (the temporary pause-menu button)
			std::uint32_t mcOptions;      // bit 0: Minecraft's sneak is "Toggle"; bit 1: its sprint is "Toggle"
			std::uint32_t pad2[2];
		};
		static_assert(sizeof(Header) == 0xD0);

		constexpr std::uint64_t kOffRing = 0x100;
		constexpr std::uint64_t kRingHead = 0x00, kRingTail = 0x40, kRingData = 0x80;
		constexpr std::uint64_t kRingBytes = 64ull << 20;  // like SkyCraft: one message (the atlas) may use half
		constexpr std::uint64_t kRingDataBytes = kRingBytes - kRingData;
		// Input ring (Skyrim -> Minecraft) and the HUD overlay's triple buffer (Minecraft -> Skyrim), SkyCraft's layouts.
		constexpr std::uint64_t kOffInput = kOffRing + kRingBytes;
		constexpr std::uint64_t kInputHead = 0x00, kInputTail = 0x40, kInputData = 0x80;
		constexpr std::uint32_t kInputEntries = 4096;
		constexpr std::uint64_t kOffOverlayCtl = kOffInput + 0x20000;
		constexpr std::uint64_t kOverlayDirty = 4;
		constexpr std::uint64_t kOffOverlayPixels = kOffOverlayCtl + 0x1000;
		// Step 5e-4: the visit state (Skyrim's at +0, Minecraft's at +0x100, each led by a u32 sequence number that is odd
		// while being written) and the collision ring (Skyrim -> Minecraft; SkyCraft's layout: head, tail, data).
		constexpr std::uint64_t kOffVisit = kOffOverlayPixels + 3 * kOverlaySlotBytes;
		constexpr std::uint64_t kOffSkyVisit = kOffVisit, kOffMcVisit = kOffVisit + 0x100, kOffWaterGrid = kOffVisit + 0x200;
		constexpr std::uint64_t kOffCollision = kOffVisit + 0x1000;
		constexpr std::uint64_t kCollisionBytes = 32ull << 20;
		constexpr std::uint64_t kColHead = 0x00, kColTail = 0x40, kColData = 0x80;
		constexpr std::uint64_t kColDataBytes = kCollisionBytes - kColData;
		// Step 5e-2, combat (SkyCraft's actor table and event ring): Skyrim's people near Steve (Skyrim -> Minecraft: u32
		// sequence number as above, u32 count, records from +0x40), and what Minecraft's combat did (Minecraft -> Skyrim:
		// head, tail, 32-byte events).
		constexpr std::uint64_t kOffActors = kOffCollision + kCollisionBytes;
		constexpr std::uint64_t kActorTableBytes = 0x4000;
		constexpr std::uint64_t kOffEvents = kOffActors + kActorTableBytes;
		constexpr std::uint64_t kEventHead = 0x00, kEventTail = 0x40, kEventData = 0x80;
		constexpr std::uint32_t kEventEntries = 256;
		constexpr std::uint64_t kEventRingBytes = 0x3000;
		static_assert(0x40 + sizeof(ActorRecord) * kMaxActors <= kActorTableBytes);
		static_assert(kEventData + sizeof(McEvent) * kEventEntries <= kEventRingBytes);
		// Step 5d-3, pose stream (protocol/avatar-link.md section 6; newest only, sequence rule as the visit state). Since
		// version 22 (5d-6a) it also carries the live appearance file at kPoseAppearance and kPosePath, as Steve's does.
		constexpr std::uint64_t kOffPose = kOffEvents + kEventRingBytes;
		constexpr std::uint64_t kPoseNames = 0x40, kPoseBones = 0x4040, kPoseBytes = 0x8000;
		static_assert(kPoseBones + std::uint64_t(kMaxPoseBones) * 32 <= kPoseBytes);
		// Step 5d-5, Steve's pose (Minecraft writes, we read; same layout), plus at kPoseAppearance: u32 appearance revision,
		// u32 pad, then the appearance file's path (UTF-8, NUL-ended) at kPosePath.
		constexpr std::uint64_t kOffMcPose = kOffPose + kPoseBytes;
		constexpr std::uint64_t kPoseAppearance = 0x6040, kPoseOverlay = 0x6044, kPosePath = 0x6048, kPosePathBytes = 1024;
		static_assert(kPosePath + kPosePathBytes <= kPoseBytes);
		// Step 5d-7b, the Dragonborn visiting Minecraft (Skyrim writes, newest only, sequence rule as the visit state; fields from +8):
		// where Skyrim's movement has put him, for Minecraft's player to follow (AvatarLink.h, DragonVisit).
		constexpr std::uint64_t kOffDragonVisit = kOffMcPose + kPoseBytes, kDragonVisitBytes = 0x200;  // 0x200 since version 23
		// Step 5d-7b2: Minecraft's keys and mouse for Skyrim (Minecraft writes; same sequence rule, fields from +8; DragonDrive).
		constexpr std::uint64_t kOffDragonDrive = kOffDragonVisit + 0x100;  // +0x100 since version 23 (was +0x80)
		static_assert(8 + sizeof(DragonVisit) <= 0x100 && 0x100 + 8 + sizeof(DragonDrive) <= kDragonVisitBytes);
		// Step 6c-1 (version 24): the Dragonborn's Skyrim interface, Skyrim -> Minecraft; the same triple buffer as the HUD overlay
		// (control word, frames at +8, slot headers from +0x40), in the other direction. Skyrim's back slot starts at 1, Minecraft's front at 2.
		constexpr std::uint64_t kOffSkyUiCtl = (kOffDragonVisit + kDragonVisitBytes + 0xFFF) & ~0xFFFull;
		constexpr std::uint64_t kOffSkyUiPixels = kOffSkyUiCtl + 0x1000;
		// Step 6d-1 (version 26): the mob table (Minecraft -> Skyrim): u32 sequence (odd while being written), u32 count, u32 frame, then
		// McMob records from +0x40.
		constexpr std::uint64_t kOffMobs = kOffSkyUiPixels + 3 * kOverlaySlotBytes, kMobBytes = 0x4000;
		static_assert(0x40 + sizeof(McMob) * kMaxMobs <= kMobBytes);
		constexpr std::uint64_t kMappingBytes = kOffMobs + kMobBytes;
		struct InputEntry
		{
			std::uint16_t type, code;
			std::int32_t  a, b, c;
		};
		static_assert(sizeof(InputEntry) == 16);

		enum : std::uint32_t
		{
			kPad = 0,
			kAtlas = 1,
			kTexture = 4,
			// 5 was Steve's body as triangles (retired in 5d-5c; the number stays unused)
			kHand = 10  // ours: the first-person arm and held item, in Minecraft view space; 20 to 22: terrain (AvatarLink.h)
		};


		std::uint8_t* gView = nullptr;

		// What arrived, for the log (once every 10 seconds) and for drawing (AvatarRender.cpp).
		std::mutex gLock;
		std::unordered_map<std::uint32_t, Texture> gTextures;
		std::vector<Batch>  gHandBatches;  // his first-person hand this frame
		std::vector<Vertex> gHandVertices;
		std::vector<TerrainMessage> gTerrain;  // step 5d-7a: waiting for the main thread (TakeTerrain)
		std::uint64_t       gHandMessages = 0, gEmptyHands = 0, gOtherMessages = 0, gBadMessages = 0;
		bool                gMinecraftSeen = false;
		std::uint32_t       gLastMcPid = 0;
		auto                gNextReport = std::chrono::steady_clock::now();

		Header* Head() { return reinterpret_cast<Header*>(gView); }

		std::atomic_ref<std::uint64_t> RingField(std::uint64_t offset)
		{
			return std::atomic_ref<std::uint64_t>(*reinterpret_cast<std::uint64_t*>(gView + kOffRing + offset));
		}

		// A mesh message (his first-person hand): batches, then vertices.
		bool OnMesh(const std::uint8_t* p, std::uint32_t bytes, std::vector<Batch>& a_batches, std::vector<Vertex>& a_vertices)
		{
			if (bytes < 8) {
				++gBadMessages;
				return false;
			}
			std::uint32_t batchCount, vertexCount;
			std::memcpy(&batchCount, p, 4);
			std::memcpy(&vertexCount, p + 4, 4);
			const std::uint64_t need = 8ull + batchCount * sizeof(Batch) + std::uint64_t(vertexCount) * sizeof(Vertex);
			if (need != bytes) {
				++gBadMessages;
				return false;
			}
			a_batches.resize(batchCount);
			a_vertices.resize(vertexCount);
			std::memcpy(a_batches.data(), p + 8, batchCount * sizeof(Batch));
			std::memcpy(a_vertices.data(), p + 8 + batchCount * sizeof(Batch), std::size_t(vertexCount) * sizeof(Vertex));
			return true;
		}

		void OnHand(const std::uint8_t* p, std::uint32_t bytes)
		{
			if (!OnMesh(p, bytes, gHandBatches, gHandVertices)) return;
			++gHandMessages;
			if (gHandBatches.empty()) ++gEmptyHands;
		}

		void Store(std::uint32_t a_id, std::uint32_t a_w, std::uint32_t a_h, const std::uint8_t* a_begin, const std::uint8_t* a_end)
		{
			static std::uint32_t versions = 0;
			auto&                t = gTextures[a_id];
			t.width = a_w;
			t.height = a_h;
			t.rgba.assign(a_begin, a_end);
			t.version = ++versions;  // the renderer remakes its copy when this changes
		}

		void OnTexture(const std::uint8_t* p, std::uint32_t bytes)
		{
			if (bytes < 16) {
				++gBadMessages;
				return;
			}
			std::uint32_t id, w, h;
			std::memcpy(&id, p, 4);
			std::memcpy(&w, p + 4, 4);
			std::memcpy(&h, p + 8, 4);
			if (16ull + std::uint64_t(w) * h * 4 != bytes) {
				++gBadMessages;
				return;
			}
			Store(id, w, h, p + 16, p + bytes);
			SKSE::log::info("Avatar link: texture {} arrived ({}x{})", id, w, h);
		}

		// Minecraft's combined block and item atlas: texture 0, used by held items (and blocks later).
		void OnAtlas(const std::uint8_t* p, std::uint32_t bytes)
		{
			if (bytes < 8) {
				++gBadMessages;
				return;
			}
			std::uint32_t w, h;
			std::memcpy(&w, p, 4);
			std::memcpy(&h, p + 4, 4);
			if (8ull + std::uint64_t(w) * h * 4 != bytes) {
				++gBadMessages;
				return;
			}
			Store(0, w, h, p + 8, p + bytes);
			SKSE::log::info("Avatar link: block and item atlas arrived ({}x{})", w, h);
		}

		void Report()
		{
			const auto now = std::chrono::steady_clock::now();
			if (now < gNextReport) return;
			gNextReport = now + std::chrono::seconds(10);
			if (!gHandMessages && !gOtherMessages && !gBadMessages) return;
			std::size_t missingTextures = 0;
			for (const auto& b : gHandBatches) {
				if (b.texture != 0 && !gTextures.contains(b.texture)) ++missingTextures;
			}
			// Kind 5 (the old streamed body) counts as "other": a Minecraft mod older than link version 16 would show here.
			SKSE::log::info(
				"Avatar link: in 10 s, {} first-person hand frames ({} empty), {} other and {} bad messages. Last hand: {} batches, "
				"{} vertices, {} use a missing texture; {} textures held",
				gHandMessages, gEmptyHands, gOtherMessages, gBadMessages, gHandBatches.size(), gHandVertices.size(), missingTextures,
				gTextures.size());
			gHandMessages = gEmptyHands = gOtherMessages = gBadMessages = 0;
		}
	}

	void Start()
	{
		HANDLE mapping = ::CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, static_cast<DWORD>(kMappingBytes >> 32),
			static_cast<DWORD>(kMappingBytes & 0xFFFFFFFF), kMappingName);
		if (!mapping) {
			SKSE::log::error("Avatar link: could not create shared memory (Windows error {})", ::GetLastError());
			return;
		}
		gView = static_cast<std::uint8_t*>(::MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0));
		if (!gView) {
			SKSE::log::error("Avatar link: could not map shared memory (Windows error {})", ::GetLastError());
			return;
		}
		std::memset(gView, 0, kOffRing + kRingData);  // header and ring indexes; a fresh start
		std::memset(gView + kOffInput, 0, kInputData);
		std::memset(gView + kOffOverlayCtl, 0, 0x1000);
		std::memset(gView + kOffVisit, 0, 0x1000);
		std::memset(gView + kOffCollision, 0, kColData);
		std::memset(gView + kOffDragonVisit, 0, kDragonVisitBytes);
		std::memset(gView + kOffSkyUiCtl, 0, 0x1000);
		std::memset(gView + kOffMobs, 0, 0x40);
		auto* h = Head();
		h->skyrimPid = ::GetCurrentProcessId();
		h->skyrimHeartbeatMs = ::GetTickCount64();
		h->version = kVersion;
		std::atomic_thread_fence(std::memory_order_release);
		h->magic = kMagic;  // last: Minecraft only accepts the mapping once this is set
		SKSE::log::info("Avatar link: shared memory ready ({} MB); waiting for Minecraft", kMappingBytes >> 20);
	}

	void SetWanted(bool a_want)
	{
		if (gView) std::atomic_ref<std::uint32_t>(reinterpret_cast<Header*>(gView)->wantAvatar).store(a_want ? 1 : 0, std::memory_order_release);
	}

	void SetMotion(float a_speed, std::uint32_t a_flags, float a_lookYaw, float a_lookPitch, float a_moveYaw)
	{
		if (!gView) return;
		auto* h = reinterpret_cast<Header*>(gView);
		std::atomic_ref<float>(h->speed).store(a_speed, std::memory_order_relaxed);
		std::atomic_ref<std::uint32_t>(h->motionFlags).store(a_flags, std::memory_order_relaxed);
		std::atomic_ref<float>(h->lookYaw).store(a_lookYaw, std::memory_order_relaxed);
		std::atomic_ref<float>(h->lookPitch).store(a_lookPitch, std::memory_order_relaxed);
		std::atomic_ref<float>(h->moveYaw).store(a_moveYaw, std::memory_order_relaxed);
	}

	bool MinecraftBodyYaw(float& a_out)
	{
		if (!gView) return false;
		auto* h = reinterpret_cast<Header*>(gView);
		if (std::atomic_ref<std::uint32_t>(h->mcBodyValid).load(std::memory_order_acquire) == 0) return false;
		a_out = std::atomic_ref<float>(h->mcBodyYaw).load(std::memory_order_relaxed);
		return true;
	}

	void Frame()
	{
		if (!gView) return;
		auto* h = Head();
		std::atomic_ref<std::uint64_t>(h->skyrimHeartbeatMs).store(::GetTickCount64(), std::memory_order_release);
		const std::uint32_t mcPid = std::atomic_ref<std::uint32_t>(h->mcPid).load(std::memory_order_acquire);
		if (mcPid != gLastMcPid) {
			gLastMcPid = mcPid;
			gMinecraftSeen = mcPid != 0;
			SKSE::log::info("Avatar link: Minecraft connected (pid {})", mcPid);
		}

		// Read everything in the ring.
		std::scoped_lock lock(gLock);
		const std::uint64_t head = RingField(kRingHead).load(std::memory_order_acquire);
		std::uint64_t       tail = RingField(kRingTail).load(std::memory_order_relaxed);
		const std::uint8_t* data = gView + kOffRing + kRingData;
		while (tail < head) {
			const std::uint64_t pos = tail % kRingDataBytes;
			std::uint32_t type, bytes;
			std::memcpy(&type, data + pos, 4);
			std::memcpy(&bytes, data + pos + 4, 4);
			if (type == kPad) {
				tail += kRingDataBytes - pos;  // the writer skipped to the start of the ring
				continue;
			}
			if (pos + 8 + bytes > kRingDataBytes) {  // cannot happen with a correct writer
				++gBadMessages;
				tail = head;
				break;
			}
			const std::uint8_t* payload = data + pos + 8;
			switch (type) {
			case kTexture: OnTexture(payload, bytes); break;
			case kAtlas: OnAtlas(payload, bytes); break;
			case kHand: OnHand(payload, bytes); break;
			case kTerrainStart:
			case kTerrainSection:
			case kTerrainEnd:
			case kTerrainDrop: gTerrain.push_back({ type, std::vector<std::uint8_t>(payload, payload + bytes) }); break;
			default: ++gOtherMessages; break;
			}
			tail += (8ull + bytes + 7) & ~7ull;
		}
		RingField(kRingTail).store(tail, std::memory_order_release);
		Report();
	}
}

namespace AvatarLink
{
	void WithHand(const std::function<void(const std::vector<Batch>&, const std::vector<Vertex>&,
			const std::unordered_map<std::uint32_t, Texture>&)>& a_use)
	{
		std::scoped_lock lock(gLock);
		a_use(gHandBatches, gHandVertices, gTextures);
	}

	void CountAttack()
	{
		if (gView) std::atomic_ref<std::uint32_t>(Head()->attackCount).fetch_add(1, std::memory_order_relaxed);
	}

	void WriteDragonVisit(const DragonVisit& a_visit)
	{
		if (!gView) return;
		auto       seq = std::atomic_ref<std::uint32_t>(*reinterpret_cast<std::uint32_t*>(gView + kOffDragonVisit));
		const auto s = seq.load(std::memory_order_relaxed);
		seq.store(s + 1, std::memory_order_relaxed);  // odd: being written
		std::atomic_thread_fence(std::memory_order_release);
		std::memcpy(gView + kOffDragonVisit + 8, &a_visit, sizeof(a_visit));
		seq.store(s + 2, std::memory_order_release);
	}

	bool ReadDragonDrive(DragonDrive& a_out)
	{
		if (!gView) return false;
		auto seq = std::atomic_ref<std::uint32_t>(*reinterpret_cast<std::uint32_t*>(gView + kOffDragonDrive));
		for (int attempt = 0; attempt < 3; ++attempt) {
			const auto s1 = seq.load(std::memory_order_acquire);
			if (s1 == 0) return false;
			if (s1 & 1) continue;
			std::memcpy(&a_out, gView + kOffDragonDrive + 8, sizeof(a_out));
			std::atomic_thread_fence(std::memory_order_acquire);
			if (seq.load(std::memory_order_relaxed) == s1) return true;
		}
		return false;
	}

	namespace
	{
		std::uint32_t gSkyUiBack = 1;  // our private slot; Minecraft's front starts at 2, the middle at 0
	}

	std::uint8_t* SkyUiBackSlot()
	{
		return gView ? gView + kOffSkyUiPixels + kOverlaySlotBytes * gSkyUiBack : nullptr;
	}

	void PublishSkyUi(std::uint32_t a_width, std::uint32_t a_height, std::uint64_t a_frameId)
	{
		if (!gView) return;
		auto* header = reinterpret_cast<OverlaySlotHeader*>(gView + kOffSkyUiCtl + 0x40 + 0x40 * gSkyUiBack);
		header->width = a_width;
		header->height = a_height;
		header->flags = 0;  // rows top-down
		header->frameId = a_frameId;
		auto state = std::atomic_ref<std::uint32_t>(*reinterpret_cast<std::uint32_t*>(gView + kOffSkyUiCtl));
		gSkyUiBack = state.exchange(gSkyUiBack | static_cast<std::uint32_t>(kOverlayDirty), std::memory_order_acq_rel) & 3;
		std::atomic_ref<std::uint64_t>(*reinterpret_cast<std::uint64_t*>(gView + kOffSkyUiCtl + 8)).fetch_add(1, std::memory_order_relaxed);
	}

	bool ReadMobs(std::vector<McMob>& a_out)
	{
		if (!gView) return false;
		auto* base = gView + kOffMobs;
		auto  seq = std::atomic_ref<std::uint32_t>(*reinterpret_cast<std::uint32_t*>(base));
		for (int attempt = 0; attempt < 3; ++attempt) {
			const auto s1 = seq.load(std::memory_order_acquire);
			if (s1 == 0) return false;
			if (s1 & 1) continue;
			std::uint32_t count = 0;
			std::memcpy(&count, base + 4, 4);
			count = (std::min)(count, kMaxMobs);
			a_out.resize(count);
			if (count) std::memcpy(a_out.data(), base + 0x40, sizeof(McMob) * count);
			std::atomic_thread_fence(std::memory_order_acquire);
			if (seq.load(std::memory_order_relaxed) == s1) {
				for (auto& m : a_out) m.name[sizeof(m.name) - 1] = '\0';
				return true;
			}
		}
		return false;
	}

	void RequestTerrain(std::uint32_t a_request)
	{
		if (gView) std::atomic_ref<std::uint32_t>(Head()->terrainRequest).store(a_request, std::memory_order_release);
	}

	void TakeTerrain(std::vector<TerrainMessage>& a_out)
	{
		std::scoped_lock lock(gLock);
		a_out.insert(a_out.end(), std::make_move_iterator(gTerrain.begin()), std::make_move_iterator(gTerrain.end()));
		gTerrain.clear();
	}

}

// --- Step 5e-1: being Steve in Skyrim (input to Minecraft; Minecraft's HUD over Skyrim) ---------------------------
namespace AvatarLink
{
	namespace
	{
		std::uint32_t gOverlayFront = 2;  // our slot; Minecraft's back slot starts at 1, the middle at 0
	}

	void SetSkyrimFront(bool a_front)
	{
		if (gView) std::atomic_ref<std::uint32_t>(Head()->skyrimFront).store(a_front ? 1 : 0, std::memory_order_release);
	}

	void SetViewport(std::uint32_t a_width, std::uint32_t a_height)
	{
		if (!gView) return;
		std::atomic_ref<std::uint32_t>(Head()->viewportW).store(a_width, std::memory_order_relaxed);
		std::atomic_ref<std::uint32_t>(Head()->viewportH).store(a_height, std::memory_order_relaxed);
	}

	bool MinecraftAlive()
	{
		if (!gView) return false;
		const auto beat = std::atomic_ref<std::uint64_t>(Head()->mcHeartbeatMs).load(std::memory_order_acquire);
		return beat != 0 && ::GetTickCount64() - beat < 3000;
	}

	std::uint32_t McFlags()
	{
		return gView && MinecraftAlive() ? std::atomic_ref<std::uint32_t>(Head()->mcFlags).load(std::memory_order_acquire) : 0;
	}

	std::uint32_t McGuiScale()
	{
		return gView ? std::atomic_ref<std::uint32_t>(Head()->mcGuiScale).load(std::memory_order_relaxed) : 0;
	}

	void PushInput(InputType a_type, std::uint16_t a_code, std::int32_t a_a, std::int32_t a_b, std::int32_t a_c)
	{
		if (!gView) return;
		auto*      ring = gView + kOffInput;
		auto       headRef = std::atomic_ref<std::uint64_t>(*reinterpret_cast<std::uint64_t*>(ring + kInputHead));
		auto       tailRef = std::atomic_ref<std::uint64_t>(*reinterpret_cast<std::uint64_t*>(ring + kInputTail));
		const auto head = headRef.load(std::memory_order_relaxed);
		const auto tail = tailRef.load(std::memory_order_acquire);
		if (head - tail >= kInputEntries) return;  // Minecraft is not reading; drop rather than overwrite
		auto* entry = reinterpret_cast<InputEntry*>(ring + kInputData) + (head & (kInputEntries - 1));
		*entry = { static_cast<std::uint16_t>(a_type), a_code, a_a, a_b, a_c };
		headRef.store(head + 1, std::memory_order_release);
	}

	bool AcquireOverlay(const OverlaySlotHeader*& a_header, const std::uint8_t*& a_pixels)
	{
		if (!gView) return false;
		auto state = std::atomic_ref<std::uint32_t>(*reinterpret_cast<std::uint32_t*>(gView + kOffOverlayCtl));
		if (!(state.load(std::memory_order_acquire) & kOverlayDirty)) return false;
		gOverlayFront = state.exchange(gOverlayFront, std::memory_order_acq_rel) & 3;
		a_header = reinterpret_cast<const OverlaySlotHeader*>(gView + kOffOverlayCtl + 0x40 + 0x40 * gOverlayFront);
		a_pixels = gView + kOffOverlayPixels + kOverlaySlotBytes * gOverlayFront;
		return true;
	}
}

// --- Controls follow the character (owner, November 15, 2026) ----------------------------------------------------
namespace AvatarLink
{
	std::uint32_t McBinding(McBind a_action)
	{
		if (!gView || a_action < 0 || a_action >= 8) return 0;
		return std::atomic_ref<std::uint32_t>(Head()->bindActions[a_action]).load(std::memory_order_relaxed);
	}

	bool McBinds(std::uint32_t a_sdl)
	{
		if (!gView || a_sdl == 0 || a_sdl >= 512) return false;
		const auto word = std::atomic_ref<std::uint32_t>(Head()->bindMap[a_sdl >> 5]).load(std::memory_order_relaxed);
		return (word >> (a_sdl & 31)) & 1;
	}

	std::uint32_t SkyrimMenuSeq()
	{
		return gView ? std::atomic_ref<std::uint32_t>(Head()->skyrimMenuSeq).load(std::memory_order_acquire) : 0;
	}
}

namespace AvatarLink
{
	std::uint32_t McOptions()
	{
		return gView ? std::atomic_ref<std::uint32_t>(Head()->mcOptions).load(std::memory_order_relaxed) : 0;
	}
}

// --- Step 5e-4: Minecraft movement (adapted from SkyCraft's Link.cpp, MIT; third_party/skycraft.md) ---------------
namespace AvatarLink
{
	static_assert(sizeof(SkyVisit) == 56);
	static_assert(sizeof(McVisit) == 72);

	void WriteSkyVisit(const SkyVisit& a_visit)
	{
		if (!gView) return;
		auto       seq = std::atomic_ref<std::uint32_t>(*reinterpret_cast<std::uint32_t*>(gView + kOffSkyVisit));
		const auto s = seq.load(std::memory_order_relaxed);
		seq.store(s + 1, std::memory_order_relaxed);  // odd: being written
		std::atomic_thread_fence(std::memory_order_release);
		std::memcpy(gView + kOffSkyVisit + 8, &a_visit, sizeof(a_visit));
		seq.store(s + 2, std::memory_order_release);
	}

	static_assert(sizeof(WaterGrid) + 8 <= 0xE00);

	void WriteWaterGrid(const WaterGrid& a_grid)
	{
		if (!gView) return;
		auto       seq = std::atomic_ref<std::uint32_t>(*reinterpret_cast<std::uint32_t*>(gView + kOffWaterGrid));
		const auto s = seq.load(std::memory_order_relaxed);
		seq.store(s + 1, std::memory_order_relaxed);  // odd: being written
		std::atomic_thread_fence(std::memory_order_release);
		std::memcpy(gView + kOffWaterGrid + 8, &a_grid, sizeof(a_grid));
		seq.store(s + 2, std::memory_order_release);
	}

	bool ReadMcVisit(McVisit& a_out)
	{
		if (!gView || !MinecraftAlive()) return false;
		auto seq = std::atomic_ref<std::uint32_t>(*reinterpret_cast<std::uint32_t*>(gView + kOffMcVisit));
		for (int attempt = 0; attempt < 8; ++attempt) {
			const auto before = seq.load(std::memory_order_acquire);
			if (before & 1) continue;
			std::memcpy(&a_out, gView + kOffMcVisit + 8, sizeof(a_out));
			std::atomic_thread_fence(std::memory_order_acquire);
			if (seq.load(std::memory_order_relaxed) == before) return before != 0;
		}
		return false;
	}

	bool WriteCollision(ColType a_type, const void* a_payload, std::uint32_t a_bytes)
	{
		if (!gView) return false;
		auto*               ring = gView + kOffCollision;
		auto                headRef = std::atomic_ref<std::uint64_t>(*reinterpret_cast<std::uint64_t*>(ring + kColHead));
		auto                tailRef = std::atomic_ref<std::uint64_t>(*reinterpret_cast<std::uint64_t*>(ring + kColTail));
		auto*               data = ring + kColData;
		const std::uint64_t msgBytes = (8ull + a_bytes + 7) & ~7ull;
		if (msgBytes > kColDataBytes / 2) {
			SKSE::log::error("Collision: message too large ({} bytes)", msgBytes);
			return false;
		}
		auto       head = headRef.load(std::memory_order_relaxed);
		const auto tail = tailRef.load(std::memory_order_acquire);
		auto       pos = head % kColDataBytes;
		const auto pad = pos + msgBytes > kColDataBytes ? kColDataBytes - pos : 0;
		if (kColDataBytes - (head - tail) < msgBytes + pad) return false;
		if (pad) {
			const std::uint32_t padHeader[2] = { kColPad, 0 };
			std::memcpy(data + pos, padHeader, 8);
			head += pad;
			pos = 0;
		}
		const std::uint32_t header[2] = { a_type, a_bytes };
		std::memcpy(data + pos, header, 8);
		std::memcpy(data + pos + 8, a_payload, a_bytes);
		headRef.store(head + msgBytes, std::memory_order_release);
		return true;
	}

	// --- Step 5e-2: combat ---
	void WriteActors(const ActorRecord* a_records, std::uint32_t a_count)
	{
		if (!gView) return;
		a_count = std::min(a_count, kMaxActors);
		auto       seq = std::atomic_ref<std::uint32_t>(*reinterpret_cast<std::uint32_t*>(gView + kOffActors));
		const auto s = seq.load(std::memory_order_relaxed);
		seq.store(s + 1, std::memory_order_relaxed);  // odd: being written
		std::atomic_thread_fence(std::memory_order_release);
		std::memcpy(gView + kOffActors + 4, &a_count, 4);
		if (a_count) std::memcpy(gView + kOffActors + 0x40, a_records, sizeof(ActorRecord) * a_count);
		seq.store(s + 2, std::memory_order_release);
	}

	bool PopEvent(McEvent& a_out)
	{
		if (!gView) return false;
		auto*      ring = gView + kOffEvents;
		auto       headRef = std::atomic_ref<std::uint64_t>(*reinterpret_cast<std::uint64_t*>(ring + kEventHead));
		auto       tailRef = std::atomic_ref<std::uint64_t>(*reinterpret_cast<std::uint64_t*>(ring + kEventTail));
		const auto tail = tailRef.load(std::memory_order_relaxed);
		const auto head = headRef.load(std::memory_order_acquire);
		if (head == tail) return false;
		if (head - tail > kEventEntries) {  // cannot happen while Minecraft checks the tail; start over rather than read junk
			tailRef.store(head, std::memory_order_release);
			return false;
		}
		a_out = reinterpret_cast<const McEvent*>(ring + kEventData)[tail & (kEventEntries - 1)];
		tailRef.store(tail + 1, std::memory_order_release);
		return true;
	}

	bool PoseWanted()
	{
		return gView && MinecraftAlive() && std::atomic_ref<std::uint32_t>(Head()->wantPose).load(std::memory_order_acquire) != 0;
	}

	void WritePose(std::uint32_t a_skeletonVersion, const std::vector<std::string>* a_names, const PoseBone* a_bones,
		std::uint32_t a_count, std::uint32_t a_frame, double a_time, std::uint32_t a_appearanceRevision, const std::string& a_appearancePath)
	{
		if (!gView) return;
		a_count = (std::min)(a_count, kMaxPoseBones);
		auto*      base = gView + kOffPose;
		auto       seq = std::atomic_ref<std::uint32_t>(*reinterpret_cast<std::uint32_t*>(base));
		const auto s = seq.load(std::memory_order_relaxed);
		seq.store(s + 1, std::memory_order_relaxed);  // odd: being written
		std::atomic_thread_fence(std::memory_order_release);
		std::memcpy(base + 4, &a_skeletonVersion, 4);
		std::memcpy(base + 8, &a_count, 4);
		std::memcpy(base + 12, &a_frame, 4);
		std::memcpy(base + 16, &a_time, 8);
		if (a_names) {
			for (std::uint32_t i = 0; i < a_count; ++i) {
				char* slot = reinterpret_cast<char*>(base + kPoseNames + std::uint64_t(i) * kPoseNameBytes);
				std::memset(slot, 0, kPoseNameBytes);
				if (i < a_names->size()) std::memcpy(slot, (*a_names)[i].data(), (std::min<std::size_t>)((*a_names)[i].size(), kPoseNameBytes - 1));
			}
		}
		std::memcpy(base + kPoseBones, a_bones, std::size_t(a_count) * sizeof(PoseBone));
		std::memcpy(base + kPoseAppearance, &a_appearanceRevision, 4);
		char* path = reinterpret_cast<char*>(base + kPosePath);
		const auto pathBytes = (std::min<std::size_t>)(a_appearancePath.size(), kPosePathBytes - 1);
		std::memcpy(path, a_appearancePath.data(), pathBytes);
		path[pathBytes] = 0;
		seq.store(s + 2, std::memory_order_release);
	}

	bool ReadMcPose(McPose& a_into)
	{
		if (!gView || !MinecraftAlive()) return false;
		const auto* base = gView + kOffMcPose;
		auto        seq = std::atomic_ref<std::uint32_t>(*reinterpret_cast<std::uint32_t*>(const_cast<std::uint8_t*>(base)));
		for (int attempt = 0; attempt < 3; ++attempt) {
			const auto s1 = seq.load(std::memory_order_acquire);
			if (s1 == 0) return false;  // Minecraft has not written one yet
			if (s1 & 1) continue;
			std::uint32_t version, count, frame, revision, overlay;
			std::memcpy(&version, base + 4, 4);
			std::memcpy(&count, base + 8, 4);
			std::memcpy(&frame, base + 12, 4);
			std::memcpy(&revision, base + kPoseAppearance, 4);
			std::memcpy(&overlay, base + kPoseOverlay, 4);
			count = (std::min)(count, kMaxPoseBones);
			std::vector<std::string> names;
			if (version != a_into.skeletonVersion) {
				names.reserve(count);
				for (std::uint32_t i = 0; i < count; ++i) {
					const char* slot = reinterpret_cast<const char*>(base + kPoseNames + std::uint64_t(i) * kPoseNameBytes);
					names.emplace_back(slot, ::strnlen(slot, kPoseNameBytes));
				}
			}
			std::vector<PoseBone> bones(count);
			std::memcpy(bones.data(), base + kPoseBones, std::size_t(count) * sizeof(PoseBone));
			const char* path = reinterpret_cast<const char*>(base + kPosePath);
			std::string appearancePath(path, ::strnlen(path, kPosePathBytes));
			std::atomic_thread_fence(std::memory_order_acquire);
			if (seq.load(std::memory_order_acquire) != s1) continue;
			if (version != a_into.skeletonVersion) a_into.names = std::move(names);
			a_into.skeletonVersion = version;
			a_into.frame = frame;
			a_into.appearanceRevision = revision;
			a_into.overlay = overlay;
			a_into.appearancePath = std::move(appearancePath);
			a_into.bones = std::move(bones);
			return true;
		}
		return false;
	}
}
