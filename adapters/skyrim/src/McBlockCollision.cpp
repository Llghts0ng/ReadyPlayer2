// Step 5d, the Dragonborn in Minecraft (master design principle 5: the visited world sets the terrain, the avatar keeps
// its home game's movement). Skyrim's own movement must walk him over Minecraft's terrain, so Minecraft's blocks have to
// be solid ground in Skyrim's physics.
//
// Method (owner's decision, November 18, 2026, option A; master design section 16): Minecraft's blocks become REAL
// collision objects in Skyrim, so Skyrim treats them like any rock: its own ground check, jumping, landing, and later
// arrows, items and bodies. (The first method, invisible planes added to Havok's character proxy, was removed in plugin
// 0.24; see git history.)
//
// Step 5d-7a (plan: docs/research/minecraft-terrain-in-skyrim.md, confirmed by the owner November 18): Minecraft sends
// the chunk sections around its player, each as a few large boxes (its own collision shapes, merged in the mod). Skyrim
// places them in our empty cell RP2_MinecraftSpace, relative to an anchor (the corner of Minecraft's player's section),
// from the importer's set of boxes in power-of-two sizes (1/16 block to 16 blocks per side). Objects can only be scaled
// evenly, so each box is covered by at most 2 pieces per side (overlapping is fine for collision).
//
// TEST (TEMPORARY, J key): J asks Minecraft for its terrain, moves the player into the space onto Minecraft's player's
// spot, and holds him there until the boxes have loaded. J again removes the boxes and brings him back where he was.
// The boxes are visible (sampled stone, tiled) so the owner can compare the shapes with Minecraft; Shift+J hides or shows
// them (they stay solid). While there his jump reaches Minecraft's height (fJumpHeightMin). Do not save or load during
// the test (the return spot is only kept in memory).

#include "McBlockCollision.h"

#include "AvatarLink.h"
#include "McSpace.h"

#include "RE/H/hkpCapsuleShape.h"
#include "RE/H/hkpListShape.h"
#include "SteveControls.h"

namespace McBlockCollision
{
	namespace
	{
		using Clock = std::chrono::steady_clock;
		constexpr std::uint32_t    kTestKey = 0x24;  // J (DirectInput scan code)
		constexpr std::string_view kPlugin = "ReadyPlayer2.esl";
		constexpr RE::FormID       kSpaceCellLocalId = 0x980;    // importer: TerrainSpace.CellId
		constexpr RE::FormID       kSpaceMarkerLocalId = 0x981;  // importer: TerrainSpace.MarkerId
		constexpr RE::FormID       kFirstBoxLocalId = 0xA00;     // importer: TerrainSpace.FirstBoxId, + (x * 9 + y) * 9 + z
		constexpr int              kBoxSizes = 9;                // 2^0 .. 2^8 sixteenths
		constexpr RE::FormID       kXMarker = 0x3B;              // Skyrim.esm XMarker (as in Travel.cpp)
		constexpr std::size_t      kMaxObjects = 8000;

		enum class State { kIdle, kWaiting, kMoving, kHolding, kIn };
		State                            gState = State::kIdle;
		std::uint32_t                    gRequest = 0;
		Clock::time_point                gSince;
		AvatarLink::TerrainStart         gStart{};
		std::vector<std::pair<AvatarLink::TerrainSection, std::vector<AvatarLink::TerrainBox>>> gSections;
		RE::NiPoint3                     gTarget;  // his feet in the space
		float                            gHeading = 0.0f;
		std::vector<RE::ObjectRefHandle> gShown, gPending;
		RE::ObjectRefHandle              gReturn;  // XMarker where he stood before J
		std::size_t                      gBoxes = 0;

		// Owner's decisions (November 18, 2026, after the 5d-7a test): the Dragonborn's jump reaches Minecraft's height while
		// he is in Minecraft (Minecraft's world rule: a player jumps onto one block; Skyrim's own jump of about 76 units, 1.09
		// blocks, barely clears one), and the boxes are hidden but solid in the end, with a switch to show them for tests.
		constexpr const char* kJumpSetting = "fJumpHeightMin";  // Skyrim's jump height in units (default 76; UNVERIFIED exactly the peak)
		constexpr float       kMcJumpBlocks = 1.2522f;          // Minecraft player's jump peak (blocks)
		float                 gOldJump = 0.0f;                  // Skyrim's own value while ours is set (0: not set)
		bool                  gBoxesVisible = true;             // J test: shown; Shift+J switches (real trips will hide them)
		// Jump measurement for the log: the highest rise above the ground he jumped from.
		float                 gGroundZ = 0.0f, gPeakRise = 0.0f;
		bool                  gWasStanding = true;

		void SetJump(bool a_minecraft)
		{
			auto* setting = RE::GameSettingCollection::GetSingleton() ? RE::GameSettingCollection::GetSingleton()->GetSetting(kJumpSetting) : nullptr;
			if (!setting) {
				SKSE::log::warn("Minecraft terrain: game setting {} not found; jump height unchanged", kJumpSetting);
				return;
			}
			if (a_minecraft && gOldJump == 0.0f) {
				gOldJump = setting->data.f;
				setting->data.f = kMcJumpBlocks * float(McSpace::kUnitsPerBlock);
				SKSE::log::info("Minecraft terrain: jump height {:.1f} -> {:.1f} units (Minecraft's {:.2f} blocks)", gOldJump, setting->data.f, kMcJumpBlocks);
			} else if (!a_minecraft && gOldJump != 0.0f) {
				setting->data.f = gOldJump;
				SKSE::log::info("Minecraft terrain: jump height back to Skyrim's {:.1f} units", gOldJump);
				gOldJump = 0.0f;
			}
		}

		// Step assist (owner, November 18: he must walk up slabs and stairs as Steve does). Minecraft's world rule: a walker
		// steps up onto any ledge up to 0.6 blocks high without jumping. Skyrim has no step-up of its own (its stairs hide
		// ramps in their collision; no step-height setting exists in SkyrimSE.exe), so when he walks into such a ledge with
		// room above it, he is lifted onto it, from the boxes Minecraft sent (no extra shapes). PROPOSED by Claude Code in
		// place of the hidden ramps the owner agreed to (same aim, simpler, exact for every shape); ramps stay the fallback.
		struct Box16
		{
			int x0, y0, z0, x1, y1, z1;  // Minecraft sixteenths relative to the anchor
		};
		std::vector<Box16> gSolid;
		Clock::time_point  gLastStep;
		int                gSteps = 0;
		constexpr float    kNoLift = -1.0e30f;
		constexpr float    kLiftSpeed = 7.0f * 70.0f;  // units per second (7 blocks a second)
		float              gLiftTo = kNoLift, gLiftFrom = 0.0f;
		Clock::time_point  gLiftStart;
		constexpr int      kStepMax = 10;     // 0.6 blocks (9.6 sixteenths), rounded up
		constexpr int      kHeadroom = 29;    // 1.8 blocks, Minecraft's player height
		constexpr int      kJumpReach = 20;   // 1.25 blocks: the highest ledge a Minecraft jump lands on
		constexpr float    kProbeAhead = 0.35f, kProbeHalf = 0.25f;  // blocks: where his next footstep lands, and its size

		bool StepUp(RE::PlayerCharacter* a_player, bool a_standing)
		{
			using namespace std::chrono_literals;
			auto* controls = RE::PlayerControls::GetSingleton();
			if (!controls || Clock::now() - gLastStep < 150ms) return false;
			const auto in = controls->data.moveInputVec;
			if (std::fabs(in.x) + std::fabs(in.y) < 0.1f) return false;
			// Input (right, forward) -> Skyrim world -> Minecraft x, z.
			const float h = a_player->data.angle.z;
			const float wx = in.x * std::cos(h) + in.y * std::sin(h), wy = -in.x * std::sin(h) + in.y * std::cos(h);
			const float len = std::sqrt(wx * wx + wy * wy);
			const float dx = wx / len, dz = -wy / len;
			const auto  p = a_player->GetPosition();
			const auto  f = McSpace::SkyToMc(p);
			const float feet = float(f.y) * 16.0f;
			// In the air (owner's test of 0.27: jumping while pressed against a block snags on its edge and falls short): any
			// ledge above where he jumped from and within Minecraft's jump reach, never one he falls past or a fence (1.5).
			const float takeoff = gGroundZ / float(McSpace::kUnitsPerBlock) * 16.0f;
			const float cx = (float(f.x) + dx * kProbeAhead) * 16.0f, cz = (float(f.z) + dz * kProbeAhead) * 16.0f, half = kProbeHalf * 16.0f;
			auto over = [&](const Box16& b) { return b.x0 < cx + half && b.x1 > cx - half && b.z0 < cz + half && b.z1 > cz - half; };
			int best = INT_MIN;
			for (const auto& b : gSolid)
				if (over(b) && b.y1 > feet + 1.0f && b.y1 <= feet + kStepMax && b.y1 > best && (a_standing || (b.y1 > takeoff + 1.0f && b.y1 <= takeoff + kJumpReach)))
					best = b.y1;
			if (best == INT_MIN) return false;
			for (const auto& b : gSolid)
				if (over(b) && b.y1 > best && b.y0 < best + kHeadroom) return false;  // a wall, or no room to stand
			// Not in one frame (owner's test of 0.26: "a little jittery", worst on stairs): Lift raises him over a few frames.
			gLiftTo = float(best) / 16.0f * float(McSpace::kUnitsPerBlock) + 0.5f;
			gLiftFrom = p.z;
			gLiftStart = Clock::now();
			gLastStep = gLiftStart;
			++gSteps;
			return true;
		}

		// True while a step-up is under way: raises him at Minecraft-like speed (half a block in about 70 ms), leaving his
		// sideways movement to Skyrim, so he slides onto the ledge as he rises.
		bool Lift(RE::PlayerCharacter* a_player)
		{
			if (gLiftTo == kNoLift) return false;
			const float t = std::chrono::duration<float>(Clock::now() - gLiftStart).count();
			const float z = std::min(gLiftTo, gLiftFrom + kLiftSpeed * t);
			auto        p = a_player->GetPosition();
			if (p.z < z) {
				p.z = z;
				a_player->SetPosition(p, true);
			}
			if (z >= gLiftTo || t > 0.3f) gLiftTo = kNoLift;
			return true;
		}

		// Doorways (owner, November 18, test of 0.28: he cannot fit through 2-block-high holes, the size of Minecraft's doors;
		// fix it without shrinking his model). Minecraft's world rule: a player's body is a box 0.6 blocks wide and 1.8 high.
		// While he is in Minecraft his physics capsule (only the invisible shape Havok moves, not the body drawn) is trimmed to
		// fit inside that box, never made larger, and restored when he leaves. Havok's units are 69.99 Skyrim units, so
		// almost exactly one block. The log shows his shapes before and after (UNVERIFIED until then: whether the capsule is
		// what blocks him, and whether Skyrim keeps our change).
		constexpr float kMcHalfWidth = 0.3f, kMcBodyHeight = 1.8f;  // blocks (= Havok units, near enough)
		struct SavedCapsule
		{
			RE::hkpCapsuleShape* shape;
			RE::hkVector4        a, b;
			float                radius;
		};
		std::vector<SavedCapsule> gSavedCapsules;

		float Component(const RE::hkVector4& a_v, int a_i)
		{
			float f[4];
			std::memcpy(f, &a_v.quad, sizeof(f));
			return f[a_i];
		}

		RE::hkVector4 WithZ(const RE::hkVector4& a_v, float a_z)
		{
			return RE::hkVector4(Component(a_v, 0), Component(a_v, 1), a_z, Component(a_v, 3));
		}

		void FindCapsules(const RE::hkpShape* a_shape, std::vector<RE::hkpCapsuleShape*>& a_out, std::string& a_desc, int a_depth = 0)
		{
			if (!a_shape || a_depth > 4) return;
			switch (a_shape->type) {
			case RE::hkpShapeType::kCapsule:
				{
					auto* capsule = const_cast<RE::hkpCapsuleShape*>(static_cast<const RE::hkpCapsuleShape*>(a_shape));
					a_out.push_back(capsule);
					a_desc += fmt::format(" capsule(z {:.2f} to {:.2f}, radius {:.2f})", Component(capsule->vertexA, 2), Component(capsule->vertexB, 2), capsule->radius);
				}
				break;
			case RE::hkpShapeType::kList:
				a_desc += " list[";
				for (const auto& child : static_cast<const RE::hkpListShape*>(a_shape)->childInfo) FindCapsules(child.shape, a_out, a_desc, a_depth + 1);
				a_desc += " ]";
				break;
			default: a_desc += fmt::format(" shape type {}", int(a_shape->type)); break;
			}
		}

		void FitBody(RE::PlayerCharacter* a_player, bool a_minecraft)
		{
			if (!a_minecraft) {
				for (const auto& s : gSavedCapsules) {
					s.shape->vertexA = s.a;
					s.shape->vertexB = s.b;
					s.shape->radius = s.radius;
				}
				if (!gSavedCapsules.empty()) SKSE::log::info("Minecraft terrain: his physics capsule is Skyrim's size again");
				gSavedCapsules.clear();
				return;
			}
			auto* controller = a_player->GetCharController();
			if (!controller || !gSavedCapsules.empty()) return;
			std::vector<RE::hkpCapsuleShape*> capsules;
			std::string                       desc;
			for (const auto& shape : controller->shapes) {
				if (!shape) continue;
				FindCapsules(static_cast<const RE::hkpShape*>(shape->referencedObject.get()), capsules, desc);
			}
			SKSE::log::info("Minecraft terrain: his physics shapes (Havok units, about a block each):{}; controller radius {:.3f}, height {:.3f}", desc,
				controller->radius, controller->height);
			for (auto* c : capsules) {
				const float az = Component(c->vertexA, 2), bz = Component(c->vertexB, 2), r = c->radius;
				const float low = std::min(az, bz) - r, high = std::max(az, bz) + r;
				const float newR = std::min(r, kMcHalfWidth);
				const float newHigh = low + std::min(high - low, kMcBodyHeight);
				gSavedCapsules.push_back({ c, c->vertexA, c->vertexB, r });
				const float lowCentre = low + newR, highCentre = std::max(lowCentre, newHigh - newR);
				c->vertexA = WithZ(c->vertexA, az <= bz ? lowCentre : highCentre);
				c->vertexB = WithZ(c->vertexB, az <= bz ? highCentre : lowCentre);
				c->radius = newR;
				SKSE::log::info("Minecraft terrain: capsule {:.2f} wide, {:.2f} high -> {:.2f} wide, {:.2f} high (Minecraft's player: 0.60 by 1.80; the body drawn is unchanged)",
					2 * r, high - low, 2 * newR, newHigh - low);
			}
			if (capsules.empty()) SKSE::log::warn("Minecraft terrain: no capsule found in his physics shapes; his size is unchanged");
		}

		// Hidden objects keep their collision: only drawing is switched off.
		void ApplyVisibility()
		{
			for (const auto& handle : gShown)
				if (auto ref = handle.get())
					if (auto* node = ref->Get3D()) node->CullNode(!gBoxesVisible);
		}

		RE::TESObjectCELL* SpaceCell() { return RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESObjectCELL>(kSpaceCellLocalId, kPlugin); }

		RE::TESObjectSTAT* BoxForm(int a_x, int a_y, int a_z)
		{
			return RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESObjectSTAT>(kFirstBoxLocalId + RE::FormID((a_x * kBoxSizes + a_y) * kBoxSizes + a_z), kPlugin);
		}

		// Pieces in power-of-two sizes covering [a_from, a_to) (sixteenths): (start, size index).
		void Cover(int a_from, int a_to, std::vector<std::pair<int, int>>& a_out)
		{
			a_out.clear();
			int length = a_to - a_from;
			if (length <= 0) return;
			constexpr int kMax = 1 << (kBoxSizes - 1);
			if (length > kMax) {
				for (int at = a_from; at < a_to; at += kMax) a_out.emplace_back(std::min(at, a_to - kMax), kBoxSizes - 1);
				return;
			}
			int k = 0;
			while ((2 << k) <= length) ++k;
			a_out.emplace_back(a_from, k);
			if ((1 << k) < length) a_out.emplace_back(a_to - (1 << k), k);
		}

		// Minecraft sixteenths relative to the anchor -> Skyrim units in the space.
		RE::NiPoint3 ToSpace(double a_x16, double a_y16, double a_z16) { return McSpace::McToSky(a_x16 / 16.0, a_y16 / 16.0, a_z16 / 16.0); }

		void RemoveShown()
		{
			for (const auto& handle : gShown) {
				if (auto ref = handle.get()) {
					ref->Disable();
					ref->SetDelete(true);
				}
			}
			gShown.clear();
			gPending.clear();
			gBoxes = 0;
			gSolid.clear();
			gLiftTo = kNoLift;
		}

		void PlaceAll(RE::PlayerCharacter* a_player)
		{
			const auto start = Clock::now();
			std::vector<std::pair<int, int>> px, py, pz;
			std::size_t missing = 0;
			for (const auto& [section, boxes] : gSections) {
				// The section's corner relative to the anchor, in sixteenths.
				const int ox = (section.sectionX * 16 - gStart.anchorX) * 16;
				const int oy = (section.sectionY * 16 - gStart.anchorY) * 16;
				const int oz = (section.sectionZ * 16 - gStart.anchorZ) * 16;
				for (const auto& b : boxes) {
					++gBoxes;
					gSolid.push_back({ ox + b.x0, oy + b.y0, oz + b.z0, ox + b.x1, oy + b.y1, oz + b.z1 });
					Cover(ox + b.x0, ox + b.x1, px);  // Skyrim x = Minecraft x
					Cover(oz + b.z0, oz + b.z1, pz);  // Skyrim y = Minecraft -z
					Cover(oy + b.y0, oy + b.y1, py);  // Skyrim z = Minecraft y
					for (const auto& [sx, kx] : px)
						for (const auto& [sz, kz] : pz)
							for (const auto& [sy, ky] : py) {
								if (gShown.size() >= kMaxObjects) {
									++missing;
									continue;
								}
								auto* form = BoxForm(kx, kz, ky);
								if (!form) {
									++missing;
									continue;
								}
								auto ref = a_player->PlaceObjectAtMe(form, false);  // not persistent
								if (!ref) continue;
								ref->SetAngle({ 0.0f, 0.0f, 0.0f });
								// Each box mesh is centred on its origin.
								ref->SetPosition(ToSpace(sx + (1 << kx) * 0.5, sy + (1 << ky) * 0.5, sz + (1 << kz) * 0.5));
								ref->Update3DPosition(true);
								gShown.push_back(ref->GetHandle());
								gPending.push_back(ref->GetHandle());
							}
				}
			}
			const auto ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
			SKSE::log::info("Minecraft terrain: {} sections, {} boxes from Minecraft, placed as {} objects in {:.1f} ms{}", gSections.size(), gBoxes,
				gShown.size(), ms, missing ? fmt::format(" ({} pieces NOT placed: box forms missing or over {} objects)", missing, kMaxObjects) : "");
		}

		bool ReadMessages()  // true when the whole answer to our request has arrived
		{
			std::vector<AvatarLink::TerrainMessage> messages;
			AvatarLink::TakeTerrain(messages);
			bool done = false;
			for (const auto& m : messages) {
				if (m.type == AvatarLink::kTerrainStart && m.payload.size() >= sizeof(AvatarLink::TerrainStart)) {
					AvatarLink::TerrainStart s;
					std::memcpy(&s, m.payload.data(), sizeof(s));
					if (s.request != gRequest) continue;
					gStart = s;
					gSections.clear();
				} else if (m.type == AvatarLink::kTerrainSection && m.payload.size() >= sizeof(AvatarLink::TerrainSection) && gStart.request == gRequest) {
					AvatarLink::TerrainSection s;
					std::memcpy(&s, m.payload.data(), sizeof(s));
					const std::size_t have = (m.payload.size() - sizeof(s)) / sizeof(AvatarLink::TerrainBox);
					std::vector<AvatarLink::TerrainBox> boxes(std::min<std::size_t>(s.boxCount, have));
					if (!boxes.empty()) std::memcpy(boxes.data(), m.payload.data() + sizeof(s), boxes.size() * sizeof(AvatarLink::TerrainBox));
					gSections.emplace_back(s, std::move(boxes));
				} else if (m.type == AvatarLink::kTerrainEnd && m.payload.size() >= 4) {
					std::uint32_t request;
					std::memcpy(&request, m.payload.data(), 4);
					if (request == gRequest && gStart.request == gRequest) done = true;
				}
			}
			return done;
		}

		void Begin(RE::PlayerCharacter* a_player)
		{
			if (!SpaceCell() || !BoxForm(0, 0, 0)) {
				SKSE::log::warn("Minecraft terrain: the space cell or the box set is missing from {} (run the importer)", kPlugin);
				return;
			}
			if (!AvatarLink::MinecraftAlive()) {
				SKSE::log::warn("Minecraft terrain: Minecraft is not connected (start it and join a world first)");
				return;
			}
			std::vector<AvatarLink::TerrainMessage> stale;
			AvatarLink::TakeTerrain(stale);
			gRequest = std::uint32_t(::GetTickCount64()) | 1;  // never 0, and new after a restart
			gStart = {};
			gSections.clear();
			AvatarLink::RequestTerrain(gRequest);
			gState = State::kWaiting;
			gSince = Clock::now();
			SKSE::log::info("Minecraft terrain: asked Minecraft for the terrain around its player (request {})", gRequest);
			(void)a_player;
		}

		void End(RE::PlayerCharacter* a_player)
		{
			RemoveShown();
			SetJump(false);
			FitBody(a_player, false);
			gSections.clear();
			gState = State::kIdle;
			if (auto marker = gReturn.get()) {
				a_player->MoveTo(marker.get());
				marker->Disable();
				marker->SetDelete(true);
				SKSE::log::info("Minecraft terrain: boxes removed, back where J was pressed");
			} else {
				SKSE::log::warn("Minecraft terrain: boxes removed, but the return spot was lost (use the H key or a save)");
			}
			gReturn = {};
		}

		void Update(RE::PlayerCharacter* a_player)
		{
			const auto waited = Clock::now() - gSince;
			switch (gState) {
			case State::kWaiting:
				if (ReadMessages()) {
					gTarget = McSpace::McToSky(gStart.feetX - gStart.anchorX, gStart.feetY - gStart.anchorY + 0.02, gStart.feetZ - gStart.anchorZ);
					gHeading = (gStart.yaw - 180.0f) / 57.2957795f;
					if (auto* xmarker = RE::TESForm::LookupByID<RE::TESBoundObject>(kXMarker)) {
						if (auto ref = a_player->PlaceObjectAtMe(xmarker, false)) gReturn = ref->GetHandle();
					}
					auto* marker = RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESObjectREFR>(kSpaceMarkerLocalId, kPlugin);
					if (marker) a_player->MoveTo(marker);
					else a_player->CenterOnCell(SpaceCell());
					gState = State::kMoving;
					gSince = Clock::now();
					SKSE::log::info("Minecraft terrain: {} sections arrived after {} ms; Minecraft's player at ({:.2f}, {:.2f}, {:.2f}), anchor ({}, {}, {})",
						gSections.size(), std::chrono::duration_cast<std::chrono::milliseconds>(waited).count(), gStart.feetX, gStart.feetY, gStart.feetZ,
						gStart.anchorX, gStart.anchorY, gStart.anchorZ);
				} else if (waited > std::chrono::seconds(5)) {
					gState = State::kIdle;
					SKSE::log::warn("Minecraft terrain: no answer from Minecraft in 5 s (is a world open, and the mod version 17?)");
				}
				break;
			case State::kMoving:
				if (a_player->GetParentCell() == SpaceCell() && a_player->Is3DLoaded()) {
					a_player->SetPosition(gTarget, true);
					a_player->SetAngle({ 0.0f, 0.0f, gHeading });
					PlaceAll(a_player);
					gState = State::kHolding;
					gSince = Clock::now();
				} else if (waited > std::chrono::seconds(10)) {
					SKSE::log::error("Minecraft terrain: the space cell did not load in 10 s");
					End(a_player);
				}
				break;
			case State::kHolding:
				// Held on Minecraft's spot until every box has its collision, so he cannot fall through.
				a_player->SetPosition(gTarget, true);
				std::erase_if(gPending, [](const RE::ObjectRefHandle& a_handle) {
					auto ref = a_handle.get();
					return !ref || ref->Get3D() != nullptr;
				});
				if (gPending.empty() || waited > std::chrono::seconds(5)) {
					gState = State::kIn;
					SKSE::log::info("Minecraft terrain: {} objects loaded with their collision {} ms after placing{}; he is free to move", gShown.size() - gPending.size(),
						std::chrono::duration_cast<std::chrono::milliseconds>(waited).count(), gPending.empty() ? "" : " (some NOT loaded after 5 s)");
					gSince = Clock::now();
					ApplyVisibility();
					SetJump(true);
					FitBody(a_player, true);
					gWasStanding = true;
					gGroundZ = a_player->GetPosition().z;
					gPeakRise = 0.0f;
				}
				break;
			case State::kIn:
				{
					const auto p = a_player->GetPosition();
					auto*      controller = a_player->GetCharController();
					const bool standing = controller && controller->flags.any(RE::CHARACTER_FLAGS::kSupport);
					if (Lift(a_player) || StepUp(a_player, standing)) {
						gPeakRise = 0.0f;  // a step is not a jump (0.26's log counted each step as a 0.49-block jump)
						gWasStanding = true;
						gGroundZ = std::max(gGroundZ, a_player->GetPosition().z);
						break;
					}
					// Jump measurement: from the ground he left to his highest point.
					if (standing) {
						if (!gWasStanding && gPeakRise > 0.2f * float(McSpace::kUnitsPerBlock))
							SKSE::log::info("Minecraft terrain: jump peaked {:.2f} blocks above where he left the ground (expected about {:.2f})",
								gPeakRise / McSpace::kUnitsPerBlock, kMcJumpBlocks);
						gGroundZ = p.z;
						gPeakRise = 0.0f;
					} else {
						gPeakRise = std::max(gPeakRise, p.z - gGroundZ);
					}
					gWasStanding = standing;

					static auto next = Clock::now();
					if (Clock::now() < next) break;
					next = Clock::now() + std::chrono::seconds(5);
					const auto mc = McSpace::SkyToMc(p);
					SKSE::log::info("Minecraft terrain, last 5 s: feet at Minecraft ({:.2f}, {:.2f}, {:.2f}), {}, {} step-ups", mc.x + gStart.anchorX, mc.y + gStart.anchorY,
						mc.z + gStart.anchorZ, standing ? "standing" : "in the air", std::exchange(gSteps, 0));
				}
				break;
			default: break;
			}
		}

		class KeySink : public RE::BSTEventSink<RE::InputEvent*>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_events, RE::BSTEventSource<RE::InputEvent*>*) override
			{
				auto* player = RE::PlayerCharacter::GetSingleton();
				if (!player) return RE::BSEventNotifyControl::kContinue;
				if (gState != State::kIdle) Update(player);
				if (!a_events) return RE::BSEventNotifyControl::kContinue;
				auto* ui = RE::UI::GetSingleton();
				if (ui && (ui->GameIsPaused() || ui->IsMenuOpen(RE::Console::MENU_NAME))) return RE::BSEventNotifyControl::kContinue;
				for (auto* e = *a_events; e; e = e->next) {
					auto* button = e->AsButtonEvent();
					if (!button || button->GetDevice() != RE::INPUT_DEVICE::kKeyboard || !button->IsDown() || button->GetIDCode() != kTestKey ||
						!SteveControls::ForSkyrim(button))
						continue;
					auto*      input = RE::BSInputDeviceManager::GetSingleton();
					auto*      keyboard = input ? input->GetKeyboard() : nullptr;
					const bool shift = keyboard && (keyboard->IsPressed(0x2A) || keyboard->IsPressed(0x36));  // left or right Shift
					if (shift) {
						gBoxesVisible = !gBoxesVisible;
						ApplyVisibility();
						SKSE::log::info("Minecraft terrain: boxes {} (they stay solid)", gBoxesVisible ? "shown" : "hidden");
					} else if (gState == State::kIdle) Begin(player);
					else if (gState == State::kWaiting) {
						gState = State::kIdle;
						SKSE::log::info("Minecraft terrain: request cancelled");
					} else if (gState != State::kMoving) End(player);
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};
	}

	void Install()
	{
		static KeySink sink;
		if (auto* input = RE::BSInputDeviceManager::GetSingleton()) input->AddEventSink(&sink);
		SKSE::log::info("Minecraft terrain ready (test: J takes you onto Minecraft's terrain around its player, J again brings you back; {})",
			SpaceCell() ? "space cell found" : "SPACE CELL NOT FOUND, run the importer");
	}
}
