// Step 5d, the Dragonborn in Minecraft (master design principle 5: the visited world sets the terrain, the avatar keeps
// its home game's movement). Skyrim's own movement must walk him over Minecraft's terrain, so Minecraft's solid blocks
// have to be surfaces in Skyrim's character physics. Adapted from SkyCraft's skse/src/DigPhysics.cpp
// (https://github.com/chasmlol/SkyCraft), Copyright (c) 2026 chasmlol, MIT License; see third_party/skycraft.md.
// Changes for Ready Player-2 are GPL-3.0-or-later.
//
// Every Skyrim character moves with a Havok character proxy, which gathers the surfaces it touches as planes and solves
// its movement against them; each update it calls its listener's ProcessConstraintsCallback (bhkCharProxyController,
// vtable entry 1), which may add planes of its own (up to the proxy's userPlanes). Minecraft's solid blocks near the
// proxy are added there as the planes Havok would make for them, so characters stand on them, bump into them and fall
// off their edges, like any Skyrim surface. No Skyrim objects are created and nothing is drawn. The hook goes through
// the function table, not a fixed address, so it does not depend on SkyCraft's game version (1.7.104; ours 1.6.1170).
//
// GO/NO-GO TEST (TEMPORARY, step 5d-0): the J key builds a test structure of "blocks" in front of the player, or removes
// it: four one-block steps up to a floating 13 x 13 platform with a 2 x 2 hole, a pillar and a wall. They are shown with
// collision-free stone blocks (see below). Later the blocks come from Minecraft (around the Dragonborn's place there).

#include "McBlockCollision.h"

#include "BlockTest.h"
#include "McSpace.h"
#include "SteveControls.h"

namespace McBlockCollision
{
	namespace
	{
		constexpr std::uint32_t kTestKey = 0x24;  // J (DirectInput scan code)
		constexpr float         kPlaneReach = 0.6f;   // Havok units: blocks this close to the proxy become planes
		constexpr int           kWantUserPlanes = 16;  // planes each proxy may take (Havok's default: 4)
		constexpr float         kGroundBelow = 0.25f;  // blocks: feet this far into a block top still stand on it (step 5d-0 fix)
		constexpr float         kGroundAbove = 0.15f;  // blocks: and this far above it (Havok keeps a small gap)

		// A box of Minecraft block cells, solid or not. Never changed once published (readers are Havok's threads).
		struct Blocks
		{
			int                       x0 = 0, y0 = 0, z0 = 0, sx = 0, sy = 0, sz = 0;
			std::vector<std::uint8_t> solid;
			int                       platformTop = 0;  // test only: Minecraft y of the platform's top
			bool At(int a_x, int a_y, int a_z) const
			{
				const int x = a_x - x0, y = a_y - y0, z = a_z - z0;
				if (x < 0 || y < 0 || z < 0 || x >= sx || y >= sy || z >= sz) return false;
				return solid[(std::size_t(y) * sz + z) * sx + x] != 0;
			}
		};
		std::atomic<std::shared_ptr<const Blocks>> gBlocks;

		// What the hook did, for the log (every 5 seconds while blocks exist).
		std::atomic<std::uint64_t> gCalls{ 0 }, gPlanes{ 0 }, gNanos{ 0 }, gMaxNanos{ 0 }, gFull{ 0 };

		float BlocksPerHavok() { return RE::bhkWorld::GetWorldScaleInverse() / static_cast<float>(McSpace::kUnitsPerBlock); }

		struct Plane
		{
			float n[3];
			float d;  // gap between the proxy and the block (negative: overlapping)
		};

		// Minecraft's solid blocks around a proxy, as the planes Havok would make for them. A vertical capsule stands in
		// for the proxy's shape (its box). SkyCraft's BlockPlanes.
		void BlockPlanes(const Blocks& a_blocks, const RE::hkAabb& a_box, std::vector<Plane>& a_out)
		{
			alignas(16) float lo[4], hi[4];
			_mm_store_ps(lo, a_box.min.quad);
			_mm_store_ps(hi, a_box.max.quad);
			const float cx = (lo[0] + hi[0]) * 0.5f, cy = (lo[1] + hi[1]) * 0.5f;
			const float r = std::max(0.05f, std::min(hi[0] - lo[0], hi[1] - lo[1]) * 0.5f);
			float       zBot = lo[2] + r, zTop = hi[2] - r;
			if (zTop < zBot) zBot = zTop = (lo[2] + hi[2]) * 0.5f;
			const float k = BlocksPerHavok();
			// Havok box -> Minecraft blocks: x = hx, y = hz, z = -hy.
			const int x0 = int(std::floor((lo[0] - kPlaneReach) * k)), x1 = int(std::floor((hi[0] + kPlaneReach) * k));
			const int y0 = int(std::floor((lo[2] - kPlaneReach) * k)), y1 = int(std::floor((hi[2] + kPlaneReach) * k));
			const int z0 = int(std::floor(-(hi[1] + kPlaneReach) * k)), z1 = int(std::floor(-(lo[1] - kPlaneReach) * k));
			if ((x1 - x0 + 1) * (y1 - y0 + 1) * (z1 - z0 + 1) > 512) return;  // something huge (a dragon): not worth it
			auto solid = [&](int a_x, int a_y, int a_z) { return a_blocks.At(a_x, a_y, a_z); };
			for (int by = y0; by <= y1; ++by) {
				for (int bz = z0; bz <= z1; ++bz) {
					for (int bx = x0; bx <= x1; ++bx) {
						if (!solid(bx, by, bz)) continue;
						// The block in Havok space.
						const float bxl = bx / k, bxh = (bx + 1) / k;
						const float byl = -(bz + 1) / k, byh = -bz / k;
						const float bzl = by / k, bzh = (by + 1) / k;
						float d[3];
						d[0] = cx - std::clamp(cx, bxl, bxh);
						d[1] = cy - std::clamp(cy, byl, byh);
						d[2] = zTop < bzl ? zTop - bzl : (zBot > bzh ? zBot - bzh : 0.0f);
						// Faces shared with another solid block are inside the wall: no edge planes at the seams, or walking
						// over a block floor would snag.
						if (d[0] > 0 && solid(bx + 1, by, bz)) d[0] = 0;
						if (d[0] < 0 && solid(bx - 1, by, bz)) d[0] = 0;
						if (d[1] > 0 && solid(bx, by, bz - 1)) d[1] = 0;
						if (d[1] < 0 && solid(bx, by, bz + 1)) d[1] = 0;
						if (d[2] > 0 && solid(bx, by + 1, bz)) d[2] = 0;
						if (d[2] < 0 && solid(bx, by - 1, bz)) d[2] = 0;
						const float len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
						Plane       plane;
						if (len > 1e-5f) {
							plane = { { d[0] / len, d[1] / len, d[2] / len }, len - r };
						} else {
							// The capsule's core is inside the block: out through the top if the feet are near it, else the
							// nearest side.
							const float up = bzh - (zBot - r);
							const float side[4] = { cx - bxl, bxh - cx, cy - byl, byh - cy };
							const float nearest = std::min({ side[0], side[1], side[2], side[3] });
							if (up <= nearest + 0.25f || (!solid(bx, by + 1, bz) && up < 0.6f)) plane = { { 0, 0, 1 }, -up };
							else if (nearest == side[0]) plane = { { -1, 0, 0 }, -(side[0] + r) };
							else if (nearest == side[1]) plane = { { 1, 0, 0 }, -(side[1] + r) };
							else if (nearest == side[2]) plane = { { 0, -1, 0 }, -(side[2] + r) };
							else plane = { { 0, 1, 0 }, -(side[3] + r) };
						}
						if (plane.d > kPlaneReach) continue;
						bool duplicate = false;
						for (const auto& other : a_out) {
							if (std::fabs(other.d - plane.d) < 1e-3f && other.n[0] * plane.n[0] + other.n[1] * plane.n[1] + other.n[2] * plane.n[2] > 0.9999f) {
								duplicate = true;
								break;
							}
						}
						if (!duplicate) a_out.push_back(plane);
					}
				}
			}
		}

		// Is the proxy (box a_box, Havok space) standing on top of one of the blocks? Its feet must be within a little of a
		// block's top face (with open space above that block), over a cell its round footprint touches. a_gap: feet minus
		// that top, in Havok units.
		bool StandsOnBlock(const Blocks& a_blocks, const RE::hkAabb& a_box, float& a_gap)
		{
			alignas(16) float lo[4], hi[4];
			_mm_store_ps(lo, a_box.min.quad);
			_mm_store_ps(hi, a_box.max.quad);
			const float k = BlocksPerHavok();
			const float cx = (lo[0] + hi[0]) * 0.5f * k, cz = -(lo[1] + hi[1]) * 0.5f * k;  // Minecraft x and z of the centre
			const float r = std::max(0.05f, std::min(hi[0] - lo[0], hi[1] - lo[1]) * 0.5f) * k * 0.9f;
			const float feet = lo[2] * k;  // Minecraft y
			const int   by = int(std::floor(feet - kGroundBelow));  // the block whose top may be under the feet
			const float top = float(by + 1);
			const float gap = feet - top;
			if (gap < -kGroundBelow || gap > kGroundAbove) return false;
			for (int bz = int(std::floor(cz - r)); bz <= int(std::floor(cz + r)); ++bz) {
				for (int bx = int(std::floor(cx - r)); bx <= int(std::floor(cx + r)); ++bx) {
					if (!a_blocks.At(bx, by, bz) || a_blocks.At(bx, by + 1, bz)) continue;
					const float dx = cx - std::clamp(cx, float(bx), float(bx + 1)), dz = cz - std::clamp(cz, float(bz), float(bz + 1));
					if (dx * dx + dz * dz > r * r) continue;
					a_gap = gap / k;
					return true;
				}
			}
			return false;
		}

		// Step 5d-0 fix (owner's test, November 16, 2026: standing on a test block, Skyrim still said "in the air", so no
		// jumping again). Skyrim's own support check finds the ground from the contact points Havok collected, and our
		// blocks are only planes, never contact points. After Skyrim's check, a character whose feet rest on top of a block
		// is marked as standing on flat ground, as Skyrim would for a real floor. bhkCharacterController's vtable entry 0x0D
		// (CheckSupportImpl in CommonLibSSE-NG; UNVERIFIED that every support check goes through it: the log counts calls).
		std::atomic<std::uint64_t> gSupportChecks{ 0 }, gSupportGiven{ 0 }, gHavokSupported{ 0 }, gFlagSupported{ 0 };
		std::atomic<float>         gPlayerBoxBottom{ 0.0f };  // Minecraft y of the player's physics box bottom, last seen unsupported

		struct CheckSupportHook
		{
			// Declared with no parameters in CommonLibSSE-NG; any it might have are passed through untouched, to be safe.
			static void thunk(RE::bhkCharacterController* a_this, void* a_2, void* a_3, void* a_4)
			{
				func(a_this, a_2, a_3, a_4);
				++gSupportChecks;
				const auto blocks = gBlocks.load(std::memory_order_acquire);
				if (!blocks || !a_this) return;
				// Owner's test, November 18: Skyrim's flag said "in the air" while Havok's own answer was not looked at (the
				// first fix only stepped in when Havok said "unsupported", and almost never did). Both are now counted, and
				// Skyrim's flag decides.
				if (a_this->surfaceInfo.supportedState.get() == RE::hkpSurfaceInfo::SupportedState::kSupported) ++gHavokSupported;
				if (a_this->flags.any(RE::CHARACTER_FLAGS::kSupport)) {
					++gFlagSupported;
					return;
				}
				auto* controller = skyrim_cast<RE::bhkCharProxyController*>(a_this);
				auto* proxy = controller ? controller->GetCharacterProxy() : nullptr;
				if (!proxy || !proxy->shapePhantom || !proxy->shapePhantom->collidable.shape) return;
				RE::hkAabb box;
				proxy->shapePhantom->collidable.shape->GetAabbImpl(proxy->shapePhantom->motionState.transform, 0.0f, box);
				auto* player = RE::PlayerCharacter::GetSingleton();
				if (player && player->GetCharController() == a_this) {  // for the log: where the player's physics box ends
					alignas(16) float lo[4];
					_mm_store_ps(lo, box.min.quad);
					gPlayerBoxBottom.store(lo[2] * BlocksPerHavok(), std::memory_order_relaxed);
				}
				float gap = 0.0f;
				if (!StandsOnBlock(*blocks, box, gap)) return;
				auto& surface = a_this->surfaceInfo;
				surface.supportedState = RE::hkpSurfaceInfo::SupportedState::kSupported;
				surface.surfaceNormal = RE::hkVector4(0.0f, 0.0f, 1.0f, 0.0f);
				surface.surfaceVelocity = RE::hkVector4(0.0f, 0.0f, 0.0f, 0.0f);
				surface.surfaceDistanceExcess = std::max(0.0f, gap - proxy->keepDistance);
				surface.surfaceIsDynamic = false;
				a_this->supportNorm = RE::hkVector4(0.0f, 0.0f, 1.0f, 0.0f);
				a_this->flags.set(RE::CHARACTER_FLAGS::kSupport);
				++gSupportGiven;
			}
			static inline REL::Relocation<decltype(thunk)> func;
		};

		struct ProcessConstraintsHook
		{
			static void thunk(RE::bhkCharProxyController* a_this, RE::hkpCharacterProxy* a_proxy, const RE::hkArray<RE::hkpRootCdPoint>& a_manifold,
				RE::hkpSimplexSolverInput& a_input)
			{
				const int before = a_input.numConstraints;
				func(a_this, a_proxy, a_manifold, a_input);
				const auto blocks = gBlocks.load(std::memory_order_acquire);
				if (!blocks || !a_proxy || !a_proxy->shapePhantom || !a_input.constraints) return;
				const auto start = std::chrono::steady_clock::now();
				// Room for our planes: what Havok set aside, minus what Skyrim's own callback just used.
				const int room = a_proxy->userPlanes - (a_input.numConstraints - before);
				if (a_proxy->userPlanes < kWantUserPlanes) a_proxy->userPlanes = kWantUserPlanes;  // bigger arrays from the next update on
				const auto* shape = a_proxy->shapePhantom->collidable.shape;
				if (!shape) return;
				RE::hkAabb box;
				shape->GetAabbImpl(a_proxy->shapePhantom->motionState.transform, 0.0f, box);
				static thread_local std::vector<Plane> planes;
				planes.clear();
				BlockPlanes(*blocks, box, planes);
				if (!planes.empty()) {
					if (room <= 0) {
						++gFull;
					} else {
						std::ranges::sort(planes, {}, &Plane::d);
						const int count = std::min<int>(room, static_cast<int>(planes.size()));
						for (int i = 0; i < count; ++i) {
							const auto& p = planes[i];
							auto&       c = a_input.constraints[a_input.numConstraints++];
							float       w = p.d - a_proxy->keepDistance;
							float       v[3] = { 0, 0, 0 };
							if (w < 0.0f) {  // overlapping: push out at Havok's penetration recovery speed, as Skyrim's own planes do
								const float push = -w * a_proxy->penetrationRecoverySpeed;
								v[0] = p.n[0] * push, v[1] = p.n[1] * push, v[2] = p.n[2] * push;
								w = 0.0f;
							}
							c.plane = RE::hkVector4(p.n[0], p.n[1], p.n[2], w);
							c.velocity = RE::hkVector4(v[0], v[1], v[2], 0.0f);
							c.staticFriction = a_proxy->staticFriction;
							c.extraUpStaticFriction = a_proxy->extraUpStaticFriction;
							c.extraDownStaticFriction = a_proxy->extraDownStaticFriction;
							c.dynamicFriction = a_proxy->dynamicFriction;
							c.priority = 0;
						}
						gPlanes += count;
					}
				}
				const auto nanos = static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start).count());
				++gCalls;
				gNanos += nanos;
				for (auto m = gMaxNanos.load(); nanos > m && !gMaxNanos.compare_exchange_weak(m, nanos);) {}
			}
			static inline REL::Relocation<decltype(thunk)> func;
		};

		// ---- TEMPORARY test structure (J key) ------------------------------------------------------------------------
		// Each test block is shown with the stone block from the Steve-block test (BlockTest, sampled Minecraft texture).
		//
		// Since November 18, 2026 (owner's decision, option A; master design section 16): the blocks are REAL collision
		// objects. Each stone block keeps its own Havok collision and the invisible planes are off, so Skyrim treats them
		// like any rock (ground check, jumping, arrows, items). This first trial uses one placed object per block; merged
		// shapes come later if it holds. kRealObjects = false brings back the 5d-0 planes for comparison: then each
		// shown block's own collision is switched off (Skyrim's "non-collidable" layer) and one extra "control" block is
		// shown with nothing in the physics.
		constexpr bool kRealObjects = true;

		std::atomic<std::shared_ptr<const Blocks>> gTestBlocks;  // the J structure, in either mode (for the log)
		std::vector<RE::ObjectRefHandle>           gShown, gPending;
		std::chrono::steady_clock::time_point      gPlacedAt;

		void Show(RE::PlayerCharacter* a_player, RE::TESObjectSTAT* a_stone, int a_x, int a_y, int a_z)
		{
			auto ref = a_player->PlaceObjectAtMe(a_stone, false);  // not persistent: not kept in the save
			if (!ref) return;
			if (!kRealObjects) ref->SetCollision(false);
			ref->SetAngle({ 0.0f, 0.0f, 0.0f });
			ref->SetPosition(McSpace::McToSky(a_x + 0.5, a_y + 0.5, a_z + 0.5));  // the stone mesh is centred on its origin
			ref->Update3DPosition(true);
			gShown.push_back(ref->GetHandle());
			gPending.push_back(ref->GetHandle());
		}

		// Waits until every shown block has its 3D (and, as real objects, its collision) loaded; in the planes mode it
		// then switches the block's own collision off.
		void FinishShown()
		{
			if (gPending.empty()) return;
			std::erase_if(gPending, [](const RE::ObjectRefHandle& a_handle) {
				auto ref = a_handle.get();
				if (!ref) return true;
				auto* root = ref->Get3D();
				if (!root) return false;  // not loaded yet: next time
				if (!kRealObjects) root->SetCollisionLayer(RE::COL_LAYER::kNonCollidable);
				return true;
			});
			if (!gPending.empty()) return;
			const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - gPlacedAt).count();
			if (kRealObjects) SKSE::log::info("Block physics test: {} real blocks loaded with their own collision, {} ms after placing", gShown.size(), ms);
			else SKSE::log::info("Block physics test: {} shown blocks have their own collision switched off", gShown.size());
		}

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
		}

		void BuildTest(RE::PlayerCharacter* a_player)
		{
			const auto feet = McSpace::SkyToMc(a_player->GetPosition());
			const int  fx = int(std::floor(feet.x)), fy = int(std::floor(feet.y + 0.01)), fz = int(std::floor(feet.z));
			// The way he faces, snapped to a Minecraft axis. Skyrim heading h: forward (sin h, cos h) -> Minecraft (sin h, -cos h).
			const float h = a_player->data.angle.z;
			const float fwdX = std::sin(h), fwdZ = -std::cos(h);
			int         dx = 0, dz = 0;
			if (std::fabs(fwdX) > std::fabs(fwdZ)) dx = fwdX > 0 ? 1 : -1;
			else dz = fwdZ > 0 ? 1 : -1;
			const int lx = -dz, lz = dx;  // sideways

			constexpr int kDepth = 18, kHalfWidth = 6, kHeight = 7;
			auto          blocks = std::make_shared<Blocks>();
			const int     ax = fx + dx * kDepth + lx * kHalfWidth, bx = fx - lx * kHalfWidth;
			const int     az = fz + dz * kDepth + lz * kHalfWidth, bz = fz - lz * kHalfWidth;
			blocks->x0 = std::min({ fx, ax, bx, fx + dx * kDepth - lx * kHalfWidth });
			blocks->z0 = std::min({ fz, az, bz, fz + dz * kDepth - lz * kHalfWidth });
			blocks->y0 = fy;
			blocks->sx = std::abs(dx) * kDepth + std::abs(lx) * 2 * kHalfWidth + 1;
			blocks->sz = std::abs(dz) * kDepth + std::abs(lz) * 2 * kHalfWidth + 1;
			blocks->sy = kHeight;
			blocks->solid.assign(std::size_t(blocks->sx) * blocks->sy * blocks->sz, 0);
			blocks->platformTop = fy + 4;
			auto set = [&](int a_f, int a_l, int a_y, bool a_solid) {
				const int x = fx + dx * a_f + lx * a_l - blocks->x0, z = fz + dz * a_f + lz * a_l - blocks->z0, y = a_y - blocks->y0;
				if (x < 0 || y < 0 || z < 0 || x >= blocks->sx || y >= blocks->sy || z >= blocks->sz) return;
				blocks->solid[(std::size_t(y) * blocks->sz + z) * blocks->sx + x] = a_solid ? 1 : 0;
			};
			for (int i = 1; i <= 4; ++i)  // four steps, one block each, three wide
				for (int l = -1; l <= 1; ++l)
					for (int y = fy; y < fy + i; ++y) set(i, l, y, true);
			for (int f = 5; f <= 17; ++f)  // the platform, one block thick, top at fy + 4
				for (int l = -6; l <= 6; ++l) set(f, l, fy + 3, true);
			for (int f = 10; f <= 11; ++f)  // a 2 x 2 hole
				for (int l = 0; l <= 1; ++l) set(f, l, fy + 3, false);
			for (int y = fy + 4; y <= fy + 6; ++y) set(8, -4, y, true);  // a pillar, 3 high
			for (int l = -6; l <= 6; ++l)                                // a wall at the far edge, 2 high
				for (int y = fy + 4; y <= fy + 5; ++y) set(17, l, y, true);
			gTestBlocks.store(blocks, std::memory_order_release);
			if (!kRealObjects) gBlocks.store(blocks, std::memory_order_release);  // the planes only in the old mode
			gCalls = gPlanes = gNanos = gMaxNanos = gFull = 0;
			auto* stone = BlockTest::StoneBlock();
			if (!stone) {
				SKSE::log::warn("Block physics test: the stone block was not found (run the importer); {}",
					kRealObjects ? "no real blocks can be placed" : "the test blocks stay invisible");
				return;
			}
			const auto start = std::chrono::steady_clock::now();
			for (int y = 0; y < blocks->sy; ++y)
				for (int z = 0; z < blocks->sz; ++z)
					for (int x = 0; x < blocks->sx; ++x)
						if (blocks->solid[(std::size_t(y) * blocks->sz + z) * blocks->sx + x]) Show(a_player, stone, blocks->x0 + x, blocks->y0 + y, blocks->z0 + z);
			// The control block (planes mode only): shown, beside the second step, with nothing in the physics.
			if (!kRealObjects) Show(a_player, stone, fx + dx * 2 - lx * 3, fy, fz + dz * 2 - lz * 3);
			gPlacedAt = std::chrono::steady_clock::now();
			const auto placeMs = std::chrono::duration<double, std::milli>(gPlacedAt - start).count();
			FinishShown();
			SKSE::log::info("Block physics test: {} test blocks built at Minecraft ({}, {}, {}), facing ({}, {}), placed in {:.1f} ms: steps up to a "
							"platform (top at y {}) with a hole, a pillar and a wall",
				kRealObjects ? "REAL" : "invisible (planes)", fx, fy, fz, dx, dz, placeMs, blocks->platformTop);
		}

		void Report()
		{
			static auto next = std::chrono::steady_clock::now();
			const auto  now = std::chrono::steady_clock::now();
			if (now < next) return;
			next = now + std::chrono::seconds(5);
			const auto blocks = gTestBlocks.load();
			auto*      player = RE::PlayerCharacter::GetSingleton();
			if (!blocks || !player) return;
			const auto feetNow = McSpace::SkyToMc(player->GetPosition());
			auto*      ctrl = player->GetCharController();
			if (kRealObjects) {
				gCalls = gPlanes = gNanos = gMaxNanos = gFull = gSupportChecks = gSupportGiven = gHavokSupported = gFlagSupported = 0;
				const bool standing = ctrl && ctrl->flags.any(RE::CHARACTER_FLAGS::kSupport);
				SKSE::log::info("Block physics test (real blocks), last 5 s: player feet at y {:.2f} ({:+.2f} from the platform top), {} "
								"(expected: 'standing' whenever the feet are on a block, so he can jump again)",
					feetNow.y, feetNow.y - blocks->platformTop, standing ? "standing" : "in the air");
				return;
			}
			const auto calls = gCalls.exchange(0), planes = gPlanes.exchange(0), nanos = gNanos.exchange(0), maxNanos = gMaxNanos.exchange(0), full = gFull.exchange(0);
			const auto checks = gSupportChecks.exchange(0), given = gSupportGiven.exchange(0), havok = gHavokSupported.exchange(0),
			           flagged = gFlagSupported.exchange(0);
			const auto feet = McSpace::SkyToMc(player->GetPosition());
			auto*      controller = player->GetCharController();
			const bool onGround = controller && controller->flags.any(RE::CHARACTER_FLAGS::kSupport);
			SKSE::log::info("Block physics test, last 5 s: {} physics updates, {} block planes added, {} with no room, {:.1f} us average, {:.1f} us worst | "
							"player feet at y {:.2f} ({:+.2f} from the platform top), {} | support checks {}: Havok said supported {}, "
							"Skyrim's flag set {}, standing on a block given {}; physics box bottom at y {:.2f} "
							"(expected: 'standing' whenever the feet are on a block)",
				calls, planes, full, calls ? nanos / 1000.0 / calls : 0.0, maxNanos / 1000.0, feet.y, feet.y - blocks->platformTop, onGround ? "standing" : "in the air",
				checks, havok, flagged, given, gPlayerBoxBottom.load());
		}

		class KeySink : public RE::BSTEventSink<RE::InputEvent*>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_events, RE::BSTEventSource<RE::InputEvent*>*) override
			{
				Report();
				FinishShown();
				if (!a_events) return RE::BSEventNotifyControl::kContinue;
				auto* ui = RE::UI::GetSingleton();
				if (ui && (ui->GameIsPaused() || ui->IsMenuOpen(RE::Console::MENU_NAME))) return RE::BSEventNotifyControl::kContinue;
				for (auto* e = *a_events; e; e = e->next) {
					auto* button = e->AsButtonEvent();
					if (!button || button->GetDevice() != RE::INPUT_DEVICE::kKeyboard || !button->IsDown() || button->GetIDCode() != kTestKey ||
						!SteveControls::ForSkyrim(button))
						continue;
					if (gTestBlocks.load()) {
						gTestBlocks.store(nullptr);
						gBlocks.store(nullptr);
						RemoveShown();
						SKSE::log::info("Block physics test: test blocks removed");
					} else if (auto* player = RE::PlayerCharacter::GetSingleton()) {
						BuildTest(player);
					}
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};
	}

	void Install()
	{
		REL::Relocation<std::uintptr_t> controller{ RE::VTABLE_bhkCharProxyController[0] };
		ProcessConstraintsHook::func = controller.write_vfunc(0x1, ProcessConstraintsHook::thunk);
		// The same class's second function table: its bhkCharacterController part (step 5d-0 fix, ground check).
		REL::Relocation<std::uintptr_t> characterPart{ RE::VTABLE_bhkCharProxyController[1] };
		CheckSupportHook::func = characterPart.write_vfunc(0xD, CheckSupportHook::thunk);
		static KeySink sink;
		if (auto* input = RE::BSInputDeviceManager::GetSingleton()) input->AddEventSink(&sink);
		SKSE::log::info("Block physics ready (test: J builds or removes {} test blocks)", kRealObjects ? "real" : "invisible (planes)");
	}
}
