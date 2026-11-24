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
// Step 5d-7c (keeping up): while he is there, Minecraft sends sections that come into range as he walks, sends a section
// again when a block in it changes, and drops sections left far behind. Each section's objects are kept apart: on a
// change only the boxes that differ are swapped, and the old ones stay until the new ones are solid. If he ever reaches a
// section that has not arrived yet, he is held at his last safe spot until it has.
//
// TEST (TEMPORARY, J key): J asks Minecraft for its terrain, moves the player into the space onto Minecraft's player's
// spot, and holds him there until the boxes have loaded. J again removes the boxes and brings him back where he was.
// The boxes are visible (sampled stone, tiled) so the owner can compare the shapes with Minecraft; Shift+J hides or shows
// them (they stay solid). While there his jump reaches Minecraft's height (fJumpHeightMin). Do not save or load during
// the test (the return spot is only kept in memory).

#include "McBlockCollision.h"

#include "AvatarLink.h"
#include "DragonbornControls.h"
#include "McSpace.h"
#include "McWater.h"
#include "McMobs.h"
#include "StandInTest.h"

#include "RE/H/hkpCapsuleShape.h"
#include "RE/H/hkpConvexVerticesShape.h"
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
		constexpr std::size_t      kMaxObjects = 20000;  // 0.37 reached 8000 with 87 sections while sections changed; re-centring needs two copies for a moment

		enum class State { kIdle, kWaiting, kMoving, kHolding, kIn };
		State                            gState = State::kIdle;
		std::uint32_t                    gRequest = 0;
		Clock::time_point                gSince;
		AvatarLink::TerrainStart         gStart{};
		using SectionKey = std::tuple<int, int, int>;  // chunk section (Minecraft blocks / 16)
		std::map<SectionKey, std::vector<AvatarLink::TerrainBox>> gSections;  // arrived before he is in the space
		std::map<SectionKey, std::vector<AvatarLink::TerrainBox>> gSectionWater;  // their water (step 5d-8b, McWater.cpp)
		RE::NiPoint3                     gTarget;  // his feet in the space
		float                            gHeading = 0.0f;
		RE::ObjectRefHandle              gReturn;  // XMarker where he stood before J

		// Step 5d-7c (keeping up): what is placed, per chunk section, so that a section can be replaced when a block in it
		// changes (only the boxes that differ are swapped) or dropped when he has left it far behind.
		struct Placed
		{
			AvatarLink::TerrainBox           box;
			std::vector<RE::ObjectRefHandle> objects;
			bool                             placed = false;  // every piece exists (owner's test of 0.38: Skyrim refused them all once)
			std::vector<RE::ObjectRefHandle> next;            // re-centring: the copy at the new anchor
		};
		struct Section
		{
			std::vector<Placed>              boxes;
			std::vector<RE::ObjectRefHandle> pending;   // placed, collision not loaded yet
			std::vector<RE::ObjectRefHandle> retiring;  // replaced boxes: removed once pending is empty, so there is no gap
			std::vector<RE::ObjectRefHandle> nextPending;  // re-centring: the copy's pieces whose collision has not loaded
			Clock::time_point                changed;
			bool                             solid = false;  // all its boxes exist and have their collision (safe to walk into)
		};

		// Re-centring (DECIDED, owner, November 19, 2026; master design 16): Skyrim's space has a limited size (0.38's test: thrown
		// back 311 blocks out), so when he gets kShiftAt from its centre, a copy of every box is built shifted by whole sections
		// while he keeps walking on the old ones; once the copy is solid he is moved by the same amount in one frame and the old
		// boxes go. Minecraft sees nothing: it always gets his real Minecraft position.
		constexpr float   kShiftAt = 150.0f * 70.0f;  // units from the centre (the corner boxes are 20,000 out)
		bool              gShifting = false;
		int               gShiftX = 0, gShiftZ = 0;  // Minecraft blocks the anchor moves by (whole sections)
		Clock::time_point gShiftStart, gNextShiftTry;
		int               gShifts = 0;
		std::map<SectionKey, Section> gWorld;
		std::size_t                   gObjects = 0, gMissing = 0;
		bool                          gSolidDirty = false;
		RE::NiPoint3                  gSafe;  // his last spot with solid sections under and around his feet
		RE::NiPoint3                  gLast;  // where he was last frame (Skyrim moving him by itself is caught and undone)
		Clock::time_point             gHeldSince;
		bool                          gHolding = false;
		std::size_t                   gMisplaced = 0;  // boxes drawn away from their spot (check; expected 0)
		// For the log, every 5 seconds.
		std::size_t gNewSections = 0, gChangedSections = 0, gDroppedSections = 0, gKeptBoxes = 0, gNewBoxes = 0, gOldBoxes = 0, gHeldFrames = 0;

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
		// Smoothness check (owner, November 19: stutters from Minecraft's window when jumping up blocks or far): frames the step
		// assist moved him and its largest single move, and his largest height change between two frames otherwise.
		int                gLiftFrames = 0;
		float              gLiftMax = 0.0f, gFrameDzMax = 0.0f;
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
				gLiftMax = std::max(gLiftMax, (z - p.z) / float(McSpace::kUnitsPerBlock));
				p.z = z;
				a_player->SetPosition(p, true);
				++gLiftFrames;
			}
			if (z >= gLiftTo || t > 0.3f) gLiftTo = kNoLift;
			return true;
		}

		// Doorways (owner, November 18: he cannot fit through 2-block-high holes, the size of Minecraft's doors; fix it without
		// shrinking his model). Minecraft's world rule: a player's body is a box 0.6 blocks wide and 1.8 high. While he is in
		// Minecraft his physics shapes (only the invisible shapes Havok moves, not the body drawn) are made to fit inside that
		// box, never larger, keeping their bottom where it is, and restored when he leaves. Havok's unit is 69.99 Skyrim
		// units, almost exactly a block.
		// 0.29's log: two capsules (0.51 x 1.83 and 0.57 x 1.66 blocks) already fit, so they were not what blocked him; a
		// convex hull (Havok type 6) was not measured. 0.30 measures and fits the hull too, and logs what he touches whenever
		// he pushes forward without moving (Blocked), so the cause shows in the log either way.
		constexpr float kMcHalfWidth = 0.3f, kMcBodyHeight = 1.8f;  // blocks (= Havok units, near enough)
		struct SavedCapsule
		{
			RE::hkpCapsuleShape* shape;
			RE::hkVector4        a, b;
			float                radius;
		};
		struct SavedHull
		{
			RE::hkpConvexVerticesShape*         shape;
			RE::hkVector4                       halfExtents, centre;
			std::vector<RE::hkFourTransposedPoints> vertices;
			std::vector<RE::hkVector4>          planes;
		};
		std::vector<SavedCapsule> gSavedCapsules;
		std::vector<SavedHull>    gSavedHulls;
		bool                      gBodyFitted = false;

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

		void FindShapes(const RE::hkpShape* a_shape, std::vector<RE::hkpCapsuleShape*>& a_capsules, std::vector<RE::hkpConvexVerticesShape*>& a_hulls,
			std::string& a_desc, int a_depth = 0)
		{
			if (!a_shape || a_depth > 4) return;
			switch (a_shape->type) {
			case RE::hkpShapeType::kCapsule:
				{
					auto* capsule = const_cast<RE::hkpCapsuleShape*>(static_cast<const RE::hkpCapsuleShape*>(a_shape));
					if (std::find(a_capsules.begin(), a_capsules.end(), capsule) == a_capsules.end()) a_capsules.push_back(capsule);
					a_desc += fmt::format(" capsule(z {:.2f} to {:.2f}, radius {:.2f})", Component(capsule->vertexA, 2), Component(capsule->vertexB, 2), capsule->radius);
				}
				break;
			case RE::hkpShapeType::kConvexVertices:
				{
					auto* hull = const_cast<RE::hkpConvexVerticesShape*>(static_cast<const RE::hkpConvexVerticesShape*>(a_shape));
					if (std::find(a_hulls.begin(), a_hulls.end(), hull) == a_hulls.end()) a_hulls.push_back(hull);
					a_desc += fmt::format(" hull({} vertices, half size {:.2f} x {:.2f} x {:.2f} around z {:.2f}, radius {:.2f})", hull->numVertices,
						Component(hull->aabbHalfExtents, 0), Component(hull->aabbHalfExtents, 1), Component(hull->aabbHalfExtents, 2),
						Component(hull->aabbCenter, 2), hull->radius);
				}
				break;
			case RE::hkpShapeType::kList:
				a_desc += " list[";
				for (const auto& child : static_cast<const RE::hkpListShape*>(a_shape)->childInfo) FindShapes(child.shape, a_capsules, a_hulls, a_desc, a_depth + 1);
				a_desc += " ]";
				break;
			default: a_desc += fmt::format(" shape type {}", int(a_shape->type)); break;
			}
		}

		void FitCapsule(RE::hkpCapsuleShape* a_c)
		{
			const float az = Component(a_c->vertexA, 2), bz = Component(a_c->vertexB, 2), r = a_c->radius;
			const float low = std::min(az, bz) - r, high = std::max(az, bz) + r;
			const float newR = std::min(r, kMcHalfWidth);
			const float newHigh = low + std::min(high - low, kMcBodyHeight);
			gSavedCapsules.push_back({ a_c, a_c->vertexA, a_c->vertexB, r });
			const float lowCentre = low + newR, highCentre = std::max(lowCentre, newHigh - newR);
			a_c->vertexA = WithZ(a_c->vertexA, az <= bz ? lowCentre : highCentre);
			a_c->vertexB = WithZ(a_c->vertexB, az <= bz ? highCentre : lowCentre);
			a_c->radius = newR;
			SKSE::log::info("Minecraft terrain: capsule {:.2f} wide, {:.2f} high -> {:.2f} wide, {:.2f} high", 2 * r, high - low, 2 * newR, newHigh - low);
		}

		// Scales a hull about the middle of its bottom: its vertices, its face planes (n' = n / s, then normalised) and its box.
		void FitHull(RE::hkpConvexVerticesShape* a_h)
		{
			const float hx = Component(a_h->aabbHalfExtents, 0), hy = Component(a_h->aabbHalfExtents, 1), hz = Component(a_h->aabbHalfExtents, 2);
			const float cx = Component(a_h->aabbCenter, 0), cy = Component(a_h->aabbCenter, 1), cz = Component(a_h->aabbCenter, 2), r = a_h->radius;
			const float width = 2 * std::max(hx, hy) + 2 * r, height = 2 * hz + 2 * r;
			const float sh = width > 2 * kMcHalfWidth && hx > 0 ? std::max(0.1f, (2 * kMcHalfWidth - 2 * r) / (2 * std::max(hx, hy))) : 1.0f;
			const float sz = height > kMcBodyHeight && hz > 0 ? std::max(0.1f, (kMcBodyHeight - 2 * r) / (2 * hz)) : 1.0f;
			if (sh == 1.0f && sz == 1.0f) {
				SKSE::log::info("Minecraft terrain: hull {:.2f} wide, {:.2f} high already fits", width, height);
				return;
			}
			SavedHull saved{ a_h, a_h->aabbHalfExtents, a_h->aabbCenter, {}, {} };
			saved.vertices.assign(a_h->rotatedVertices.data(), a_h->rotatedVertices.data() + a_h->rotatedVertices.size());
			saved.planes.assign(a_h->planeEquations.data(), a_h->planeEquations.data() + a_h->planeEquations.size());
			gSavedHulls.push_back(std::move(saved));
			const float bz = cz - hz;  // scale about (cx, cy, bottom)
			auto        scale = [&](const RE::hkVector4& a_v, float a_c, float a_s) {
                float f[4];
                std::memcpy(f, &a_v.quad, sizeof(f));
                for (float& v : f) v = a_c + (v - a_c) * a_s;
                return RE::hkVector4(f[0], f[1], f[2], f[3]);
			};
			for (int i = 0; i < a_h->rotatedVertices.size(); ++i) {
				auto& four = a_h->rotatedVertices[i];
				four.x = scale(four.x, cx, sh);
				four.y = scale(four.y, cy, sh);
				four.z = scale(four.z, bz, sz);
			}
			for (int i = 0; i < a_h->planeEquations.size(); ++i) {
				auto&       plane = a_h->planeEquations[i];
				const float nx = Component(plane, 0), ny = Component(plane, 1), nz = Component(plane, 2), d = Component(plane, 3);
				const float mx = nx / sh, my = ny / sh, mz = nz / sz;
				const float d2 = d + (nx * cx + ny * cy + nz * bz) - (mx * cx + my * cy + mz * bz);
				const float len = std::sqrt(mx * mx + my * my + mz * mz);
				plane = RE::hkVector4(mx / len, my / len, mz / len, d2 / len);
			}
			a_h->aabbHalfExtents = RE::hkVector4(hx * sh, hy * sh, hz * sz, Component(a_h->aabbHalfExtents, 3));
			a_h->aabbCenter = RE::hkVector4(cx, cy, bz + hz * sz, Component(a_h->aabbCenter, 3));
			SKSE::log::info("Minecraft terrain: hull {:.2f} wide, {:.2f} high -> {:.2f} wide, {:.2f} high", width, height,
				2 * std::max(hx, hy) * sh + 2 * r, 2 * hz * sz + 2 * r);
		}

		void FitBody(RE::PlayerCharacter* a_player, bool a_minecraft)
		{
			if (!a_minecraft) {
				for (const auto& s : gSavedCapsules) {
					s.shape->vertexA = s.a;
					s.shape->vertexB = s.b;
					s.shape->radius = s.radius;
				}
				for (const auto& s : gSavedHulls) {
					std::copy(s.vertices.begin(), s.vertices.end(), s.shape->rotatedVertices.data());
					std::copy(s.planes.begin(), s.planes.end(), s.shape->planeEquations.data());
					s.shape->aabbHalfExtents = s.halfExtents;
					s.shape->aabbCenter = s.centre;
				}
				if (gBodyFitted) SKSE::log::info("Minecraft terrain: his physics shapes are Skyrim's size again");
				gSavedCapsules.clear();
				gSavedHulls.clear();
				gBodyFitted = false;
				return;
			}
			auto* controller = a_player->GetCharController();
			if (!controller || gBodyFitted) return;
			std::vector<RE::hkpCapsuleShape*>        capsules;
			std::vector<RE::hkpConvexVerticesShape*> hulls;
			std::string                              desc;
			for (const auto& shape : controller->shapes) {
				if (!shape) continue;
				FindShapes(static_cast<const RE::hkpShape*>(shape->referencedObject.get()), capsules, hulls, desc);
			}
			SKSE::log::info("Minecraft terrain: his physics shapes (Havok units, about a block each):{}; controller radius {:.3f}, height {:.3f}", desc,
				controller->radius, controller->height);
			for (auto* c : capsules) FitCapsule(c);
			for (auto* h : hulls) FitHull(h);
			gBodyFitted = true;
		}

		// What stops him (doorway diagnosis): while he pushes forward on the ground without moving, the blocks touching a
		// box around him (0.45 blocks to each side, from just above his feet to 2 blocks up), relative to his feet.
		void ReportBlocked(RE::PlayerCharacter* a_player, bool a_standing)
		{
			static RE::NiPoint3      last;
			static Clock::time_point stuckSince, nextReport;
			auto*                    controls = RE::PlayerControls::GetSingleton();
			const auto               p = a_player->GetPosition();
			const bool pushing = controls && std::fabs(controls->data.moveInputVec.x) + std::fabs(controls->data.moveInputVec.y) > 0.5f;
			const float moved = std::hypot(p.x - last.x, p.y - last.y);
			const auto  now = Clock::now();
			if (!pushing || !a_standing || moved > 2.0f) {
				last = p;
				stuckSince = now;
				return;
			}
			if (now - stuckSince < std::chrono::milliseconds(500) || now < nextReport) return;
			nextReport = now + std::chrono::seconds(2);
			const auto  f = McSpace::SkyToMc(p);
			const float fx = float(f.x) * 16, fy = float(f.y) * 16, fz = float(f.z) * 16;
			std::string touching;
			int         n = 0;
			for (const auto& b : gSolid) {
				if (b.x0 < fx + 7.2f && b.x1 > fx - 7.2f && b.z0 < fz + 7.2f && b.z1 > fz - 7.2f && b.y1 > fy + 1.0f && b.y0 < fy + 32.0f && n++ < 6)
					touching += fmt::format(" [x {:+.2f}..{:+.2f}, up {:.2f}..{:.2f}, z {:+.2f}..{:+.2f}]", (b.x0 - fx) / 16, (b.x1 - fx) / 16,
						(b.y0 - fy) / 16, (b.y1 - fy) / 16, (b.z0 - fz) / 16, (b.z1 - fz) / 16);
			}
			SKSE::log::info("Minecraft terrain: BLOCKED (pushing, not moving) at Minecraft ({:.2f}, {:.2f}, {:.2f}); blocks around him (blocks from his feet):{}",
				f.x + gStart.anchorX, f.y + gStart.anchorY, f.z + gStart.anchorZ, n ? touching : " none");
		}

		std::mutex              gVisitLock;
		AvatarLink::DragonVisit gPendingVisit{};
		bool                    gVisitPending = false;

		// Step 5d-7b: where Skyrim's movement has put him, every frame, for Minecraft's player to follow (Minecraft coordinates).
		void SendVisit(RE::PlayerCharacter* a_player, bool a_standing)
		{
			static std::uint32_t frame = 0;
			const auto           mc = McSpace::SkyToMc(a_player->GetPosition());
			AvatarLink::DragonVisit v{};
			v.flags = AvatarLink::kDragonActive | (a_standing ? AvatarLink::kDragonStanding : 0) | (a_player->IsSneaking() ? AvatarLink::kDragonSneaking : 0) |
			          (a_player->AsActorState()->IsSprinting() ? AvatarLink::kDragonSprinting : 0);
			v.frame = ++frame;
			v.x = mc.x + gStart.anchorX;
			v.y = mc.y + gStart.anchorY;
			v.z = mc.z + gStart.anchorZ;
			v.yaw = McSpace::HeadingToMcYaw(a_player->data.angle.z);
			v.pitch = a_player->data.angle.x * 57.2957795f;  // Skyrim pitch: positive looks down (UNVERIFIED sign)
			// Step 5d-7b2: where Skyrim's camera looks, for Minecraft's camera (in third person it can turn round him while he
			// stands); falls back to his own facing.
			v.camYaw = v.yaw;
			v.camPitch = v.pitch;
			auto* camera = RE::PlayerCamera::GetSingleton();
			if (camera && camera->cameraRoot) {
				const auto& r = camera->cameraRoot->world.rotate;
				const RE::NiPoint3 fwd{ r.entry[0][1], r.entry[1][1], r.entry[2][1] };  // camera forward (+Y), as BlockTest.cpp
				const float flat = std::hypot(fwd.x, fwd.y);
				if (flat > 1e-4f || std::fabs(fwd.z) > 1e-4f) {
					v.camYaw = McSpace::HeadingToMcYaw(std::atan2(fwd.x, fwd.y));
					v.camPitch = -std::atan2(fwd.z, flat) * 57.2957795f;  // Minecraft: positive looks down
				}
				if (camera->IsInFirstPerson()) v.flags |= AvatarLink::kDragonFirstPerson;
			}
			DragonbornControls::SkyrimKeys(v.skyrimKeys);
			if (DragonbornControls::MenuOpen()) v.flags |= AvatarLink::kDragonMenu;  // step 6c-2: every key and click is Skyrim's
			if (McMobs::Dead()) v.flags |= AvatarLink::kDragonDead;  // step 6d-3: Minecraft runs his death; its player stays where it is
			// Published at the end of the frame (PublishVisit, from Present, right after the pose), not now: written here, during
			// the update, Minecraft could draw the new frame's place and facing with the previous frame's pose, which is sent at
			// Present; while he moved or turned he twitched by one frame (owner's test of 0.67: only after J, only when moving).
			std::scoped_lock lock(gVisitLock);
			gPendingVisit = v;
			gVisitPending = true;
		}

		// Hidden objects keep their collision: only drawing is switched off.
		void ApplyVisibility()
		{
			for (const auto& [key, section] : gWorld)
				for (const auto& placed : section.boxes)
					for (const auto& handle : placed.objects)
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

		void Delete(const RE::ObjectRefHandle& a_handle)
		{
			if (auto ref = a_handle.get()) {
				ref->Disable();
				ref->SetDelete(true);
				if (gObjects > 0) --gObjects;
			}
		}

		// A section's corner relative to the anchor, in sixteenths.
		std::array<int, 3> Origin(const SectionKey& a_key, int a_shiftX = 0, int a_shiftZ = 0)
		{
			const auto [x, y, z] = a_key;
			return { (x * 16 - gStart.anchorX - a_shiftX) * 16, (y * 16 - gStart.anchorY) * 16, (z * 16 - gStart.anchorZ - a_shiftZ) * 16 };
		}

		// One box from Minecraft as objects from our set (at most 2 pieces per side). True when every piece exists; otherwise
		// the pieces made are removed again, so the box can be tried again whole.
		bool PlaceBox(RE::PlayerCharacter* a_player, const std::array<int, 3>& a_o, const AvatarLink::TerrainBox& a_box, std::vector<RE::ObjectRefHandle>& a_out,
			std::vector<RE::ObjectRefHandle>& a_pending)
		{
			static std::vector<std::pair<int, int>> px, py, pz;
			const auto& b = a_box;
			const std::size_t firstOut = a_out.size(), firstPending = a_pending.size();
			auto              fail = [&](const char* a_why) {
                ++gMissing;
                static Clock::time_point lastLog;
                if (Clock::now() - lastLog > std::chrono::seconds(5)) {
                    lastLog = Clock::now();
                    auto* cell = a_player->GetParentCell();
                    SKSE::log::warn("Minecraft terrain: a box could not be made ({}); he is {} the space, which is {}attached; {} objects now", a_why,
                        cell == SpaceCell() ? "in" : "NOT in", cell && cell->IsAttached() ? "" : "NOT ", gObjects);
                }
                for (std::size_t i = firstOut; i < a_out.size(); ++i) Delete(a_out[i]);
                a_out.resize(firstOut);
                a_pending.resize(firstPending);
                return false;
			};
			Cover(a_o[0] + b.x0, a_o[0] + b.x1, px);  // Skyrim x = Minecraft x
			Cover(a_o[2] + b.z0, a_o[2] + b.z1, pz);  // Skyrim y = Minecraft -z
			Cover(a_o[1] + b.y0, a_o[1] + b.y1, py);  // Skyrim z = Minecraft y
			for (const auto& [sx, kx] : px)
				for (const auto& [sz, kz] : pz)
					for (const auto& [sy, ky] : py) {
						if (gObjects >= kMaxObjects) return fail("over the object limit");
						auto* form = BoxForm(kx, kz, ky);
						if (!form) return fail("box form missing; run the importer");
						// Created at its own spot (each box mesh is centred on its origin), not placed at his feet and moved: owner's
						// test of 0.33 saw stray boxes that are not in Minecraft and got stuck in the ground once boxes were placed
						// while he walked (suspected: a move lost in a race with the object's loading; UNVERIFIED, Maintain checks).
						const auto handle = RE::TESDataHandler::GetSingleton()->CreateReferenceAtLocation(form,
							ToSpace(sx + (1 << kx) * 0.5, sy + (1 << ky) * 0.5, sz + (1 << kz) * 0.5), { 0.0f, 0.0f, 0.0f }, a_player->GetParentCell(), nullptr,
							nullptr, nullptr, {}, false, true);  // not persistent
						if (!handle) return fail("Skyrim refused to create it");
						a_out.push_back(handle);
						a_pending.push_back(handle);
						++gObjects;
					}
			return true;
		}

		bool SameBox(const AvatarLink::TerrainBox& a, const AvatarLink::TerrainBox& b) { return std::memcmp(&a, &b, sizeof(a)) == 0; }

		// A section arrived: new, or sent again because a block in it changed. Boxes that are still the same keep their
		// objects; new ones are placed; the ones that went away are removed once the new ones are solid.
		void SetSection(RE::PlayerCharacter* a_player, const SectionKey& a_key, const std::vector<AvatarLink::TerrainBox>& a_boxes)
		{
			auto [it, isNew] = gWorld.try_emplace(a_key);
			Section&            section = it->second;
			std::vector<Placed> old = std::move(section.boxes);
			std::vector<bool>   kept(old.size(), false);
			section.boxes.clear();
			const auto origin = Origin(a_key);
			for (const auto& b : a_boxes) {
				bool found = false;
				for (std::size_t j = 0; j < old.size() && !found; ++j) {
					if (kept[j] || !SameBox(old[j].box, b)) continue;
					kept[j] = found = true;
					section.boxes.push_back(std::move(old[j]));
					++gKeptBoxes;
				}
				if (found) continue;
				Placed placed{ b, {} };
				placed.placed = PlaceBox(a_player, origin, b, placed.objects, section.pending);  // Maintain tries again if not
				section.boxes.push_back(std::move(placed));
				++gNewBoxes;
			}
			for (std::size_t j = 0; j < old.size(); ++j) {
				if (kept[j]) continue;
				section.retiring.insert(section.retiring.end(), old[j].objects.begin(), old[j].objects.end());
				++gOldBoxes;
			}
			section.changed = Clock::now();
			++(isNew ? gNewSections : gChangedSections);
			gSolidDirty = true;
		}

		void DropSection(const SectionKey& a_key)
		{
			auto it = gWorld.find(a_key);
			if (it == gWorld.end()) return;
			for (const auto& placed : it->second.boxes) {
				for (const auto& handle : placed.objects) Delete(handle);
				for (const auto& handle : placed.next) Delete(handle);
			}
			for (const auto& handle : it->second.retiring) Delete(handle);
			gWorld.erase(it);
			++gDroppedSections;
			gSolidDirty = true;
		}

		// Every frame: objects whose collision has loaded leave the pending lists (hidden if the boxes are hidden), and
		// replaced boxes are removed once their section's new ones are solid (or after a second, whatever happens).
		// Objects whose collision has loaded (hidden if the boxes are hidden) leave a pending list.
		void DropLoaded(std::vector<RE::ObjectRefHandle>& a_pending)
		{
			std::erase_if(a_pending, [](const RE::ObjectRefHandle& a_handle) {
				auto ref = a_handle.get();
				if (!ref) return true;
				auto* node = ref->Get3D();
				if (!node) return false;
				node->CullNode(!gBoxesVisible);
				return true;
			});
		}

		// Boxes not made yet, in all sections (counted by Maintain).
		std::size_t gUnplaced = 0;

		std::size_t Maintain(RE::PlayerCharacter* a_player)
		{
			using namespace std::chrono_literals;
			std::size_t pending = 0;
			const auto  now = Clock::now();
			int         retries = 200;  // boxes tried again per frame
			gUnplaced = 0;
			for (auto& [key, section] : gWorld) {
				// Boxes Skyrim refused earlier are tried again (not during re-centring: the copy would miss them; they are tried
				// at the new anchor afterwards).
				std::size_t unplaced = 0;
				const auto  origin = Origin(key);
				for (auto& placed : section.boxes) {
					if (placed.placed) continue;
					if (!gShifting && retries-- > 0) placed.placed = PlaceBox(a_player, origin, placed.box, placed.objects, section.pending);
					if (!placed.placed) ++unplaced;
				}
				gUnplaced += unplaced;
				DropLoaded(section.nextPending);
				std::erase_if(section.pending, [](const RE::ObjectRefHandle& a_handle) {
					auto ref = a_handle.get();
					if (!ref) return true;
					auto* node = ref->Get3D();
					if (!node) return false;
					node->CullNode(!gBoxesVisible);
					// Check (owner's test of 0.33, stray boxes): the loaded box must be drawn where it was created.
					const auto at = ref->GetPosition(), drawn = node->world.translate;
					if (std::fabs(at.x - drawn.x) + std::fabs(at.y - drawn.y) + std::fabs(at.z - drawn.z) > 1.0f && gMisplaced++ < 3)
						SKSE::log::warn("Minecraft terrain: a box is drawn at ({:.0f}, {:.0f}, {:.0f}) but belongs at ({:.0f}, {:.0f}, {:.0f})", drawn.x, drawn.y, drawn.z,
							at.x, at.y, at.z);
					return true;
				});
				// Solid only once every box exists (0.38: Skyrim refused them all and he fell into nothing); the second's grace is
				// for collision that is slow to load, never for boxes that do not exist.
				if (unplaced == 0 && (section.pending.empty() || now - section.changed > 1s)) {
					section.solid = true;
					for (const auto& handle : section.retiring) Delete(handle);
					section.retiring.clear();
				}
				pending += section.pending.size();
			}
			if (gSolidDirty) {
				gSolid.clear();
				for (const auto& [key, section] : gWorld) {
					const auto o = Origin(key);
					for (const auto& placed : section.boxes) {
						const auto& b = placed.box;
						gSolid.push_back({ o[0] + b.x0, o[1] + b.y0, o[2] + b.z0, o[0] + b.x1, o[1] + b.y1, o[2] + b.z1 });
					}
				}
				gSolidDirty = false;
			}
			return pending;
		}

		void RemoveAll()
		{
			for (const auto& [key, section] : gWorld) {
				for (const auto& placed : section.boxes) {
					for (const auto& handle : placed.objects) Delete(handle);
					for (const auto& handle : placed.next) Delete(handle);
				}
				for (const auto& handle : section.retiring) Delete(handle);
			}
			gWorld.clear();
			gObjects = 0;
			gShifting = false;
			gSolid.clear();
			gSolidDirty = false;
			gLiftTo = kNoLift;
		}

		std::size_t BoxCount()
		{
			std::size_t n = 0;
			for (const auto& [key, section] : gWorld) n += section.boxes.size();
			return n;
		}

		void PlaceAll(RE::PlayerCharacter* a_player)
		{
			const auto start = Clock::now();
			gMissing = 0;
			for (const auto& [key, boxes] : gSections) SetSection(a_player, key, boxes);
			for (const auto& [key, water] : gSectionWater) McWater::SetSection(a_player, key, Origin(key), water);
			gSections.clear();
			gSectionWater.clear();
			gNewSections = gKeptBoxes = gNewBoxes = gOldBoxes = 0;
			const auto ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
			SKSE::log::info("Minecraft terrain: {} sections, {} boxes from Minecraft, placed as {} objects in {:.1f} ms{}", gWorld.size(), BoxCount(), gObjects, ms,
				gMissing ? fmt::format(" ({} pieces refused at first; tried again every frame)", gMissing) : "");
		}

		// Reads what Minecraft sent. Before he is in the space (a_live false) sections are kept in gSections; once he is
		// there (step 5d-7c) they are placed, replaced or dropped at once. True when the whole first answer has arrived.
		bool ReadMessages(RE::PlayerCharacter* a_player, bool a_live)
		{
			std::vector<AvatarLink::TerrainMessage> messages;
			AvatarLink::TakeTerrain(messages);
			bool done = false;
			for (const auto& m : messages) {
				if (m.type == AvatarLink::kTerrainStart && m.payload.size() >= sizeof(AvatarLink::TerrainStart)) {
					AvatarLink::TerrainStart s;
					std::memcpy(&s, m.payload.data(), sizeof(s));
					if (s.request != gRequest || a_live) continue;
					gStart = s;
					gSections.clear();
					gSectionWater.clear();
				} else if (m.type == AvatarLink::kTerrainSection && m.payload.size() >= sizeof(AvatarLink::TerrainSection) && gStart.request == gRequest) {
					AvatarLink::TerrainSection s;
					std::memcpy(&s, m.payload.data(), sizeof(s));
					const std::size_t have = (m.payload.size() - sizeof(s)) / sizeof(AvatarLink::TerrainBox);
					std::vector<AvatarLink::TerrainBox> boxes(std::min<std::size_t>(s.boxCount, have));
					if (!boxes.empty()) std::memcpy(boxes.data(), m.payload.data() + sizeof(s), boxes.size() * sizeof(AvatarLink::TerrainBox));
					// Step 5d-8b (link 21): then u32 waterCount and the water boxes, same format.
					std::vector<AvatarLink::TerrainBox> water;
					const std::size_t waterAt = sizeof(s) + boxes.size() * sizeof(AvatarLink::TerrainBox);
					if (m.payload.size() >= waterAt + 4) {
						std::uint32_t count;
						std::memcpy(&count, m.payload.data() + waterAt, 4);
						water.resize(std::min<std::size_t>(count, (m.payload.size() - waterAt - 4) / sizeof(AvatarLink::TerrainBox)));
						if (!water.empty()) std::memcpy(water.data(), m.payload.data() + waterAt + 4, water.size() * sizeof(AvatarLink::TerrainBox));
					}
					const SectionKey key{ s.sectionX, s.sectionY, s.sectionZ };
					if (a_live) {
						SetSection(a_player, key, boxes);
						McWater::SetSection(a_player, key, Origin(key), water);
					} else {
						gSections[key] = std::move(boxes);
						gSectionWater[key] = std::move(water);
					}
				} else if (m.type == AvatarLink::kTerrainDrop && m.payload.size() >= sizeof(AvatarLink::TerrainDrop) && gStart.request == gRequest) {
					AvatarLink::TerrainDrop d;
					std::memcpy(&d, m.payload.data(), sizeof(d));
					const SectionKey key{ d.sectionX, d.sectionY, d.sectionZ };
					if (a_live) {
						DropSection(key);
						McWater::DropSection(key);
					} else {
						gSections.erase(key);
						gSectionWater.erase(key);
					}
				} else if (m.type == AvatarLink::kTerrainEnd && m.payload.size() >= 4) {
					std::uint32_t request;
					std::memcpy(&request, m.payload.data(), 4);
					if (request == gRequest && gStart.request == gRequest) done = true;
				}
			}
			return done;
		}

		// Step 5d-7c: the sections around his feet (his own and the one below) are there and solid. If he has reached one
		// that has not arrived yet (Minecraft is slower than his feet), he is held at his last safe spot until it has.
		// Re-centring, step 1: the copy of every box, shifted by whole sections, while he keeps walking on the old ones.
		void BeginShift(RE::PlayerCharacter* a_player, const RE::NiPoint3& a_p)
		{
			const auto mc = McSpace::SkyToMc(a_p);  // relative to the anchor
			gShiftX = int(std::round(mc.x / 16.0)) * 16;
			gShiftZ = int(std::round(mc.z / 16.0)) * 16;
			if (gShiftX == 0 && gShiftZ == 0) return;
			bool ok = true;
			for (auto& [key, section] : gWorld) {
				const auto origin = Origin(key, gShiftX, gShiftZ);
				for (auto& placed : section.boxes)
					if (placed.placed && ok) ok = PlaceBox(a_player, origin, placed.box, placed.next, section.nextPending);
			}
			if (!ok) {  // Skyrim refused some: the copy is dropped and tried again later
				for (auto& [key, section] : gWorld) {
					for (auto& placed : section.boxes) {
						for (const auto& handle : placed.next) Delete(handle);
						placed.next.clear();
					}
					section.nextPending.clear();
				}
				gNextShiftTry = Clock::now() + std::chrono::seconds(2);
				SKSE::log::warn("Minecraft terrain: re-centring put off for 2 s (Skyrim refused some boxes of the copy)");
				return;
			}
			gShifting = true;
			gShiftStart = Clock::now();
		}

		// Re-centring, step 2: once the copy has its collision, he moves onto it in one frame and the old boxes go. True when done.
		bool FinishShift(RE::PlayerCharacter* a_player)
		{
			std::size_t pending = 0;
			for (const auto& [key, section] : gWorld) pending += section.nextPending.size();
			if (pending > 0 && Clock::now() - gShiftStart < std::chrono::seconds(3)) return false;
			// Minecraft +x is Skyrim +x; Minecraft +z is Skyrim -y. The anchor moves by the shift, so he moves back by it.
			const RE::NiPoint3 delta{ -float(gShiftX * McSpace::kUnitsPerBlock), float(gShiftZ * McSpace::kUnitsPerBlock), 0.0f };
			for (auto& [key, section] : gWorld) {
				for (auto& placed : section.boxes) {
					for (const auto& handle : placed.objects) Delete(handle);
					placed.objects = std::move(placed.next);
					placed.next.clear();
				}
				for (const auto& handle : section.retiring) Delete(handle);
				section.retiring.clear();
				section.pending = std::move(section.nextPending);
				section.nextPending.clear();
			}
			gStart.anchorX += gShiftX;
			gStart.anchorZ += gShiftZ;
			McWater::Shift(delta);  // water is not ground: moved in this frame, no copy needed
			a_player->SetPosition(a_player->GetPosition() + delta, true);
			gSafe += delta;
			gLast += delta;
			gLiftTo = kNoLift;
			gSolidDirty = true;
			gShifting = false;
			++gShifts;
			SKSE::log::info("Minecraft terrain: re-centred by {} x {} blocks after {} ms{}; anchor now ({}, {}, {})", gShiftX, gShiftZ,
				std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - gShiftStart).count(),
				pending ? fmt::format(" ({} pieces of the copy still loading after 3 s)", pending) : "", gStart.anchorX, gStart.anchorY, gStart.anchorZ);
			return true;
		}

		bool GroundReady(const RE::NiPoint3& a_p, std::string* a_why = nullptr)
		{
			const auto mc = McSpace::SkyToMc(a_p);
			const int  x = int(std::floor(mc.x + gStart.anchorX)) >> 4, z = int(std::floor(mc.z + gStart.anchorZ)) >> 4;
			const int  y = int(std::floor(mc.y + gStart.anchorY)) >> 4, below = int(std::floor(mc.y + gStart.anchorY - 1.0)) >> 4;
			for (const int sy : { y, below }) {
				auto it = gWorld.find({ x, sy, z });
				if (it != gWorld.end() && it->second.solid) continue;
				if (a_why)
					*a_why = fmt::format("section ({}, {}, {}) {} (his feet at Minecraft ({:.2f}, {:.2f}, {:.2f}))", x, sy, z,
						it == gWorld.end() ? "has not arrived" : "is not solid yet", mc.x + gStart.anchorX, mc.y + gStart.anchorY, mc.z + gStart.anchorZ);
				return false;
			}
			return true;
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
			gSectionWater.clear();
			AvatarLink::RequestTerrain(gRequest);
			gState = State::kWaiting;
			gSince = Clock::now();
			SKSE::log::info("Minecraft terrain: asked Minecraft for the terrain around its player (request {})", gRequest);
			(void)a_player;
		}

		// Step 6d-3: after his death, Minecraft's player respawned somewhere else (his bed or the world spawn; master design 4.12
		// item 10). The visit starts again there without leaving the space cell: the old boxes, water and stand-ins go, he is held
		// where he is (no ground under him meanwhile), and the new terrain is asked for. Minecraft's player does not follow him
		// until he stands on the new terrain (kDragonDead in the visit), so the request is answered at the respawn point.
		bool gRespawning = false;

		void HoldVisit()
		{
			std::scoped_lock lock(gVisitLock);
			gPendingVisit.flags |= AvatarLink::kDragonActive | AvatarLink::kDragonDead;
			gVisitPending = true;
		}

		void Respawn(RE::PlayerCharacter* a_player, double a_x, double a_y, double a_z)
		{
			RemoveAll();
			McWater::Clear();
			McMobs::Clear();  // stand-ins only: Skyrim's own death stays off
			DragonbornControls::SetVisiting(false);
			std::vector<AvatarLink::TerrainMessage> stale;
			AvatarLink::TakeTerrain(stale);
			gRequest = std::uint32_t(::GetTickCount64()) | 1;
			gStart = {};
			gSections.clear();
			gSectionWater.clear();
			gRespawning = true;
			gHolding = false;
			HoldVisit();
			AvatarLink::RequestTerrain(gRequest);
			gState = State::kWaiting;
			gSince = Clock::now();
			SKSE::log::info("Minecraft terrain: Minecraft respawned him at ({:.1f}, {:.1f}, {:.1f}); asked for the terrain there (request {})", a_x, a_y, a_z, gRequest);
			(void)a_player;
		}

		void End(RE::PlayerCharacter* a_player)
		{
			RemoveAll();
			McWater::Clear();
			McMobs::EndVisit(a_player);  // step 6d-3: Skyrim's own death rules again
			gRespawning = false;
			SetJump(false);
			FitBody(a_player, false);
			{
				std::scoped_lock lock(gVisitLock);
				gVisitPending = false;  // a frame still waiting must not switch the visit back on
			}
			AvatarLink::WriteDragonVisit({});  // flags 0: Minecraft's player moves by itself again
			DragonbornControls::SetVisiting(false);
			gSections.clear();
			gSectionWater.clear();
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
				if (gRespawning) {  // step 6d-3: in the space with no boxes; held until the new terrain is there
					a_player->SetPosition(gLast, true);
					HoldVisit();
				}
				if (ReadMessages(a_player, false)) {
					gTarget = McSpace::McToSky(gStart.feetX - gStart.anchorX, gStart.feetY - gStart.anchorY + 0.02, gStart.feetZ - gStart.anchorZ);
					gHeading = (gStart.yaw - 180.0f) / 57.2957795f;
					if (!gRespawning) {  // a respawn is already in the space, and the way back to Skyrim is kept
						if (auto* xmarker = RE::TESForm::LookupByID<RE::TESBoundObject>(kXMarker)) {
							if (auto ref = a_player->PlaceObjectAtMe(xmarker, false)) gReturn = ref->GetHandle();
						}
						auto* marker = RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESObjectREFR>(kSpaceMarkerLocalId, kPlugin);
						if (marker) a_player->MoveTo(marker);
						else a_player->CenterOnCell(SpaceCell());
					}
					gState = State::kMoving;
					gSince = Clock::now();
					SKSE::log::info("Minecraft terrain: {} sections arrived after {} ms; Minecraft's player at ({:.2f}, {:.2f}, {:.2f}), anchor ({}, {}, {})",
						gSections.size(), std::chrono::duration_cast<std::chrono::milliseconds>(waited).count(), gStart.feetX, gStart.feetY, gStart.feetZ,
						gStart.anchorX, gStart.anchorY, gStart.anchorZ);
				} else if (gRespawning && waited > std::chrono::seconds(10)) {
					SKSE::log::warn("Minecraft terrain: no terrain from Minecraft's respawn point in 10 s, so the visit ends");
					End(a_player);
				} else if (!gRespawning && waited > std::chrono::seconds(5)) {
					gState = State::kIdle;
					SKSE::log::warn("Minecraft terrain: no answer from Minecraft in 5 s (is a world open, and the mod version 17?)");
				}
				break;
			case State::kMoving:
				// The cell must be attached too (0.38: J again 5 s after leaving, and Skyrim refused all but one box).
				if (a_player->GetParentCell() == SpaceCell() && SpaceCell()->IsAttached() && a_player->Is3DLoaded()) {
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
				// Held on Minecraft's spot until every box exists (tried again each frame) and has its collision, so he cannot fall
				// through. If the boxes cannot be made in 10 s, the visit ends rather than dropping him into nothing (0.38).
				a_player->SetPosition(gTarget, true);
				if (gRespawning) HoldVisit();
				if (const auto pending = Maintain(a_player); gUnplaced > 0 && waited > std::chrono::seconds(10)) {
					SKSE::log::error("Minecraft terrain: {} boxes could not be made in 10 s, so the visit ends", gUnplaced);
					End(a_player);
				} else if (gUnplaced == 0 && (pending == 0 || waited > std::chrono::seconds(5))) {
					gState = State::kIn;
					SKSE::log::info("Minecraft terrain: {} objects loaded with their collision {} ms after placing{}; he is free to move", gObjects - pending,
						std::chrono::duration_cast<std::chrono::milliseconds>(waited).count(), pending == 0 ? "" : " (some NOT loaded after 5 s)");
					gSince = Clock::now();
					gSafe = gLast = gTarget;
					gHolding = false;
					gMisplaced = 0;
					gNewSections = gChangedSections = gDroppedSections = gKeptBoxes = gNewBoxes = gOldBoxes = gHeldFrames = 0;
					ApplyVisibility();
					SetJump(true);
					FitBody(a_player, true);
					DragonbornControls::SetVisiting(true);  // step 5d-7b2: Minecraft's window may drive him now
					if (gRespawning) SKSE::log::info("Minecraft terrain: he stands at Minecraft's respawn point; Minecraft's player follows him again");
					gRespawning = false;
					gWasStanding = true;
					gGroundZ = a_player->GetPosition().z;
					gPeakRise = 0.0f;
				}
				break;
			case State::kIn:
				{
					// He died or a save was loaded (owner's test of 0.37: Skyrim's fall damage killed him and Skyrim reloaded the save;
					// the put-back below then pushed him around Skyrim's own world): the visit ends.
					// Step 6d-3 fix (1.0.1; owner's test of 1.0.0: dying in Minecraft ended the visit): while McMobs runs Minecraft's
					// death he is essential and kneels, and IsDead() counts that as dead; only a real Skyrim death ends the visit now.
					const auto life = a_player->AsActorState()->GetLifeState();
					const bool reallyDead = a_player->IsDead() && !McMobs::Dead() && !a_player->AsActorState()->IsBleedingOut();
					if (a_player->IsDead() && !reallyDead) {
						static bool logged = false;
						if (!logged) {
							logged = true;
							SKSE::log::info("Minecraft terrain: he is down (life state {}) while Minecraft's death runs; the visit goes on", static_cast<int>(life));
						}
					}
					if (reallyDead || a_player->GetParentCell() != SpaceCell()) {
						SKSE::log::warn("Minecraft terrain: he {}, so the visit ends", reallyDead ? fmt::format("died (life state {})", static_cast<int>(life)) : "left the space (a save was loaded?)");
						End(a_player);
						break;
					}
					// Step 5d-7c: sections new in range, changed, or left behind (they wait while the boxes are being re-centred).
					if (!gShifting) ReadMessages(a_player, true);
					Maintain(a_player);
					McWater::Update(a_player);
					McMobs::Update(a_player);  // step 6d-1: stand-ins for the mobs near him
					// Step 6d-3: Minecraft's player respawned after his death. Far from him (his bed or the world spawn), the visit starts
					// again there; near (a totem saved him, or the spawn is where he fell), he simply goes on.
					if (double rx, ry, rz; McMobs::TakeRespawn(rx, ry, rz)) {
						const auto mc = McSpace::SkyToMc(a_player->GetPosition());
						const double dx = rx - (mc.x + gStart.anchorX), dy = ry - (mc.y + gStart.anchorY), dz = rz - (mc.z + gStart.anchorZ);
						if (dx * dx + dy * dy + dz * dz > 3.0 * 3.0) {
							Respawn(a_player, rx, ry, rz);
							break;
						}
						SKSE::log::info("Minecraft terrain: Minecraft's player lives again where he is; the visit goes on");
					}
					// Re-centring: finish a copy that is ready, or start one when he is far from the space's centre.
					if (gShifting) {
						if (FinishShift(a_player)) Maintain(a_player);  // the step assist's box list at the new anchor this frame already
					}
					else if (!gHolding && Clock::now() >= gNextShiftTry) {
						const auto here = a_player->GetPosition();
						if (std::fabs(here.x) > kShiftAt || std::fabs(here.y) > kShiftAt) BeginShift(a_player, here);
					}
					auto p = a_player->GetPosition();
					if (const float dz = std::fabs(p.z - gLast.z) / float(McSpace::kUnitsPerBlock); dz < 5.0f) gFrameDzMax = std::max(gFrameDzMax, dz);
					// Skyrim moving him by itself (owner's test of 0.34: thrown back to the space's centre, then inside the ground):
					// no walk or fall covers 5 blocks in one frame, so he is put back and it is logged. If Skyrim keeps doing it
					// (owner's test of 0.35: put back every frame, hanging stuck), the visit ends instead (J's way back).
					if ((p - gLast).Length() > 5.0f * float(McSpace::kUnitsPerBlock)) {
						static Clock::time_point firstJump;
						static int               jumps = 0;
						if (Clock::now() - firstJump > std::chrono::seconds(2)) {
							firstJump = Clock::now();
							jumps = 0;
						}
						const auto from = McSpace::SkyToMc(gLast), to = McSpace::SkyToMc(p);
						SKSE::log::warn("Minecraft terrain: Skyrim moved him by itself from Minecraft ({:.2f}, {:.2f}, {:.2f}) to ({:.2f}, {:.2f}, {:.2f}), {:.0f} units from the space's centre; {}",
							from.x + gStart.anchorX, from.y + gStart.anchorY, from.z + gStart.anchorZ, to.x + gStart.anchorX, to.y + gStart.anchorY, to.z + gStart.anchorZ,
							gLast.Length(), jumps < 2 ? "put back" : "third time in 2 s, so the visit ends");
						if (++jumps >= 3) {
							End(a_player);
							break;
						}
						a_player->SetPosition(gLast, true);
						p = gLast;
					}
					std::string why;
					if (GroundReady(p, &why)) {
						if (gHolding) SKSE::log::info("Minecraft terrain: let go after {} ms (the section arrived)", std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - gHeldSince).count());
						gHolding = false;
						gSafe = p;
					} else if (!gHolding || Clock::now() - gHeldSince < std::chrono::seconds(5)) {
						if (!gHolding) {
							gHolding = true;
							gHeldSince = Clock::now();
							SKSE::log::info("Minecraft terrain: held at his last safe spot ({:.0f} units away): {}", (p - gSafe).Length(), why);
						}
						++gHeldFrames;
						a_player->SetPosition(gSafe, true);
						p = gSafe;
					} else {
						// 0.33 held him for good; 0.36 to 0.38 let him go after 2 s, and 0.38 dropped him into nothing when Skyrim
						// refused the boxes. Ground that is still missing after 5 s ends the visit instead.
						SKSE::log::warn("Minecraft terrain: held 5 s and the ground is still missing ({}; {} boxes not made), so the visit ends", why, gUnplaced);
						End(a_player);
						break;
					}
					gLast = p;
					auto*      controller = a_player->GetCharController();
					const bool standing = controller && controller->flags.any(RE::CHARACTER_FLAGS::kSupport);
					ReportBlocked(a_player, standing);
					SendVisit(a_player, standing);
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
					SKSE::log::info("Minecraft terrain smoothness, last 5 s: the step assist lifted him in {} frames (largest lift in one frame {:.3f} blocks); largest height change between two frames {:.3f} blocks",
						std::exchange(gLiftFrames, 0), std::exchange(gLiftMax, 0.0f), std::exchange(gFrameDzMax, 0.0f));
					SKSE::log::info("Minecraft terrain, last 5 s: {} new sections, {} changed ({} boxes kept, {} placed, {} removed), {} dropped; {} sections, {} objects now, {} re-centrings so far{}{}{}",
						std::exchange(gNewSections, 0), std::exchange(gChangedSections, 0), std::exchange(gKeptBoxes, 0), std::exchange(gNewBoxes, 0), std::exchange(gOldBoxes, 0),
						std::exchange(gDroppedSections, 0), gWorld.size(), gObjects, gShifts, gHeldFrames ? fmt::format("; held {} frames waiting for a section", gHeldFrames) : "",
						gMissing ? fmt::format("; {} pieces refused so far, {} boxes still not made", std::exchange(gMissing, 0), gUnplaced) : "",
						gMisplaced ? fmt::format("; {} boxes drawn away from their spot (expected 0)", gMisplaced) : "");
					gHeldFrames = 0;
				}
				break;
			default: break;
			}
		}

		// The visit's engine work runs on Skyrim's main thread, once a frame (November 22, 2026). Until plugin 0.90 it ran inside the
		// input listener below, which Skyrim calls on its worker threads (our log: six threads in one session, the main thread
		// 8872 among them): stand-ins were made and moved while Skyrim's own threads updated them, and Skyrim crashed in their
		// movement code six times (docs/research/dragonborn-combat-in-minecraft.md, "Crash investigation"). The listener now only
		// notes the frame and the J presses; SKSE's task queue runs the work on the main thread.
		std::atomic_bool gFrameQueued{ false };
		std::atomic_int  gJPresses{ 0 }, gShiftJPresses{ 0 };

		void MainThreadFrame()
		{
			gFrameQueued = false;
			static std::uint32_t loggedThread = 0;
			if (const auto thread = ::GetCurrentThreadId(); thread != loggedThread) {
				if (loggedThread != 0) SKSE::log::warn("Minecraft terrain: the frame's work moved from thread {} to {} (expected one main thread)", loggedThread, thread);
				else SKSE::log::info("Minecraft terrain: the visit's work runs on thread {} (the main thread)", thread);
				loggedThread = thread;
			}
			auto* player = RE::PlayerCharacter::GetSingleton();
			if (!player) return;
			if (gState != State::kIdle) Update(player);
			for (int n = gShiftJPresses.exchange(0); n > 0; --n) {
				gBoxesVisible = !gBoxesVisible;
				ApplyVisibility();
				SKSE::log::info("Minecraft terrain: boxes {} (they stay solid)", gBoxesVisible ? "shown" : "hidden");
			}
			for (int n = gJPresses.exchange(0); n > 0; --n) {
				if (gState == State::kIdle) Begin(player);
				else if (gState == State::kWaiting && gRespawning) End(player);  // step 6d-3: he is in the space; J takes him home
				else if (gState == State::kWaiting) {
					gState = State::kIdle;
					SKSE::log::info("Minecraft terrain: request cancelled");
				} else if (gState != State::kMoving) End(player);
			}
		}

		// Notes that a frame's work is wanted; MainUpdateHook runs it on the main thread. (0.91 queued it with SKSE's task
		// queue instead: owner's test, November 22, its tasks ran on five worker threads too, and Skyrim crashed the same way.)
		void QueueFrame() { gFrameQueued = true; }

		// Skyrim's main-loop update, called once a frame on the main thread (Address Library 35551 + 0x11F SE, 36544 + 0x160 AE:
		// the call other SKSE plugins hook for "once a frame on the main thread"). The visit's work runs just before it, while
		// none of Skyrim's own threads is updating characters.
		struct MainUpdateHook
		{
			static void thunk(RE::Main* a_this, float a_delta)
			{
				if (gFrameQueued.exchange(false) || gState != State::kIdle || gJPresses > 0 || gShiftJPresses > 0) MainThreadFrame();
				StandInTest::MainThreadFrame();  // TEMPORARY experiment (key N)
				func(a_this, a_delta);
			}
			static inline REL::Relocation<decltype(thunk)> func;
		};

		bool InstallMainUpdate()
		{
			REL::Relocation<std::uintptr_t> site{ RELOCATION_ID(35551, 36544), REL::Relocate(0x11F, 0x160) };
			const auto*                     code = reinterpret_cast<const std::uint8_t*>(site.address());
			if (code[0] != 0xE8) {  // must be a direct call (E8 + 32-bit offset); otherwise nothing is changed
				SKSE::log::error("Minecraft terrain: the main-loop update call was not found (byte {:02X} at SkyrimSE.exe+{:X}); visits are off",
					code[0], site.address() - REL::Module::get().base());
				return false;
			}
			std::int32_t rel = 0;
			std::memcpy(&rel, code + 1, 4);
			const auto target = site.address() + 5 + static_cast<std::intptr_t>(rel);
			SKSE::AllocTrampoline(256);  // shared with AvatarRender and SteveCamera (set up once)
			MainUpdateHook::func = SKSE::GetTrampoline().write_call<5>(site.address(), MainUpdateHook::thunk);
			SKSE::log::info("Minecraft terrain: the visit's work runs from the main-loop update (call at SkyrimSE.exe+{:X} to SkyrimSE.exe+{:X})",
				site.address() - REL::Module::get().base(), target - REL::Module::get().base());
			return true;
		}

		class KeySink : public RE::BSTEventSink<RE::InputEvent*>
		{
		public:
			// Called every frame (also with no events). Only notes what happened; the work runs in MainThreadFrame.
			RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_events, RE::BSTEventSource<RE::InputEvent*>*) override
			{
				if (a_events) {
					auto* ui = RE::UI::GetSingleton();
					const bool blocked = ui && (ui->GameIsPaused() || ui->IsMenuOpen(RE::Console::MENU_NAME));
					for (auto* e = *a_events; e && !blocked; e = e->next) {
						auto* button = e->AsButtonEvent();
						if (!button || button->GetDevice() != RE::INPUT_DEVICE::kKeyboard || !button->IsDown() || button->GetIDCode() != kTestKey ||
							!SteveControls::ForSkyrim(button))
							continue;
						auto*      input = RE::BSInputDeviceManager::GetSingleton();
						auto*      keyboard = input ? input->GetKeyboard() : nullptr;
						// Shift from the real keyboard, or forwarded from Minecraft's window (owner, November 22: Shift+N did not work there).
						const bool shift = (keyboard && (keyboard->IsPressed(0x2A) || keyboard->IsPressed(0x36))) || DragonbornControls::KeyHeld(0x2A) || DragonbornControls::KeyHeld(0x36);  // left or right Shift
						++(shift ? gShiftJPresses : gJPresses);
					}
				}
				if (gState != State::kIdle || gJPresses > 0 || gShiftJPresses > 0) QueueFrame();
				return RE::BSEventNotifyControl::kContinue;
			}
		};
	}

	bool McToSpace(double a_x, double a_y, double a_z, RE::NiPoint3& a_out)
	{
		if (gState != State::kIn) return false;
		a_out = McSpace::McToSky(a_x - gStart.anchorX, a_y - gStart.anchorY, a_z - gStart.anchorZ);
		return true;
	}

	bool BoxesVisible() { return gBoxesVisible; }

	void SetVisiting(bool a_visiting)
	{
		// Launcher L2c: a trip with the Dragonborn does what J does. A press is queued only when it changes something.
		if (a_visiting == Visiting()) return;
		SKSE::log::info("Minecraft terrain: {} (trip with the Dragonborn, launcher L2c)", a_visiting ? "going onto Minecraft's terrain" : "coming home");
		++gJPresses;
		QueueFrame();
	}

	bool Visiting() { return gState != State::kIdle; }

	void PublishVisit()
	{
		AvatarLink::DragonVisit v;
		{
			std::scoped_lock lock(gVisitLock);
			if (!gVisitPending) return;
			v = gPendingVisit;
			gVisitPending = false;
		}
		// Camera parity (owner, November 20): where Skyrim's camera is and looks, read now (end of the frame: where the picture
		// was taken from), so Minecraft's camera can sit exactly there instead of Minecraft's own third-person place.
		auto* camera = RE::PlayerCamera::GetSingleton();
		if (camera && camera->cameraRoot) {
			const auto&        world = camera->cameraRoot->world;
			const auto&        r = world.rotate;
			const RE::NiPoint3 fwd{ r.entry[0][1], r.entry[1][1], r.entry[2][1] };  // camera forward (+Y), as SendVisit
			const float        flat = std::hypot(fwd.x, fwd.y);
			if (flat > 1e-4f || std::fabs(fwd.z) > 1e-4f) {
				v.camYaw = McSpace::HeadingToMcYaw(std::atan2(fwd.x, fwd.y));
				v.camPitch = -std::atan2(fwd.z, flat) * 57.2957795f;
			}
			const auto mc = McSpace::SkyToMc(world.translate);
			v.camX = mc.x + gStart.anchorX;
			v.camY = mc.y + gStart.anchorY;
			v.camZ = mc.z + gStart.anchorZ;
			v.flags |= AvatarLink::kDragonCamera;
		}
		AvatarLink::WriteDragonVisit(v);
	}

	void Install()
	{
		if (!InstallMainUpdate()) return;  // no safe place to run the visit: J stays off
		static KeySink sink;
		if (auto* input = RE::BSInputDeviceManager::GetSingleton()) input->AddEventSink(&sink);
		SKSE::log::info("Minecraft terrain ready (test: J takes you onto Minecraft's terrain around its player, J again brings you back; {})",
			SpaceCell() ? "space cell found" : "SPACE CELL NOT FOUND, run the importer");
	}
}
