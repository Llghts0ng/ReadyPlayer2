// Step 5d-8, Minecraft's water as Skyrim water, so the visiting Dragonborn swims the Skyrim way (owner's decision,
// November 18, 2026; docs/research/minecraft-water-in-skyrim.md).
//
// Method since plugin 0.49: a small grid of our water pieces (TerrainWater.cs, 16 x 16 blocks, 16 deep; a water-shader
// plane and a swim box on Havok's water layer, the box's top is the surface) travels with him. The grid is 5 x 5 tiles
// of 16 x 16 blocks (0.50; 8 x 8 in 0.49), fixed to the block grid, centred on the tile he is in. A tile where Minecraft
// has water gets a piece, its top at that water's surface. When he crosses into another tile, only the far row of pieces
// is moved to the new far side (switched off, moved, switched on: at least 16 blocks from him).
// 0.49's log: crossing from one piece into the next also costs one frame without water (no piece moved then); 0.50
// uses pieces twice as wide (half the crossings) and, for that frame, carries on his up or down movement from the frame
// before (no gravity), so he neither drops nor stops (owner: "freezing in the water is just as bad as falling").
// 0.50 also has a second layer of the same grid, shifted half a tile in x and z (owner's idea, as with the ground: "made
// the next block appear overlapping the previous"): every border of one layer lies in the middle of a piece of the
// other, so he swims into the next piece before he leaves the last (UNVERIFIED that Skyrim then keeps his water; 0.48's
// hand-over differed: its new piece appeared around him and the old was switched off). The piece he is in is never
// switched off or moved while Minecraft still has the same water there.
//
// Why (owner's tests, November 19): 0.48 had two 16 x 16 pieces centred on him, handing over every 4 blocks. Each
// hand-over cost exactly one frame without water (the log: one "GAP" per hand-over), and he fell a little "each time I
// hit the edge of the water". Skyrim loses his water for a frame whenever the piece he is in is switched off, even if
// another piece is already on around him. Swimming from one piece into the next one beside it is fine (0.47). Earlier:
// a piece made or switched on by itself always worked (5d-8a, 0.43); hundreds of pieces over a lake (0.41 to 0.47)
// failed where pieces were just being made; telling Skyrim the height without a piece did nothing (0.45, 0.46). Pieces
// are never removed during the visit (modders report crashes when water objects are removed while the game runs), only
// switched off; all are removed when the visit ends.
//
// Known limits: water more than 16 blocks below the surface is not water for him (the piece is 16 deep); a tile with
// two surface heights (a stream stepping down) takes the most common one.

#include "McWater.h"

#include "McSpace.h"

#include <detours/detours.h>

namespace McWater
{
	namespace
	{
		using Clock = std::chrono::steady_clock;
		constexpr std::string_view kPlugin = "ReadyPlayer2.esl";
		constexpr RE::FormID       kFirstWaterLocalId = 0xD00;  // importer: TerrainWater.FirstWaterId, + (x * 5 + y) * 5 + z
		constexpr int              kWideIndex = 4, kDeepIndex = 4;  // 16 blocks wide and long, 16 deep
		constexpr int              kTile = 16;                      // blocks
		constexpr int              kMaxHold = 3;                    // frames his swim is carried on when a border loses his water
		constexpr int              kReach = 2;                      // tiles each way: a 5 x 5 grid
		constexpr int              kPerFrame = 4;                   // pieces placed at most per frame, nearest first
		constexpr double           kWindow = 24.0;                  // water this far above or below his feet counts (blocks)

		struct Section
		{
			std::array<int, 3>                  origin;  // sixteenths, relative to the anchor (moved by Shift)
			std::vector<AvatarLink::TerrainBox> boxes;
		};
		std::map<SectionKey, Section> gWater;

		struct Piece
		{
			RE::ObjectRefHandle handle;
			bool                on = false;
			int                 layer = 0;       // 0, or 1: shifted half a tile in x and z (overlap, owner's idea)
			int                 tx = 0, tz = 0;  // its tile in that layer (Minecraft blocks / kTile, relative to the anchor)
			double              top = 0;         // its surface (Minecraft blocks relative to the anchor)
		};
		std::vector<Piece> gPieces;

		bool        gDirty = true;
		int         gCentreX = INT_MIN, gCentreZ = INT_MIN, gFramesSinceLook = 0;
		std::size_t gWetFrames = 0, gGapFrames = 0, gFrames = 0, gPlaced = 0, gPlacedUnderHim = 0;
		int         gPlacedThisFrame = 0, gPlacedLastFrame = 0;
		bool        gUnderHimThisFrame = false, gUnderHimLastFrame = false;
		std::size_t gHolds = 0;
		int         gHolding = 0;
		bool        gSkyWaterLastFrame = false;
		float       gLastFeetZ = 0, gLastRise = 0;  // his height last frame, and how much it changed in the frame before (units)

		int FloorDiv(double a_v, int a_d) { return int(std::floor(a_v / a_d)); }

		// Minecraft's water surface over the column (a_x, a_z) near height a_y (blocks relative to the anchor), or none.
		std::optional<double> SurfaceAt(double a_x, double a_y, double a_z)
		{
			const double x = a_x * 16.0, y = a_y * 16.0, z = a_z * 16.0;
			std::optional<double> best;
			for (const auto& [key, section] : gWater)
				for (const auto& b : section.boxes) {
					const auto& o = section.origin;
					if (x < o[0] + b.x0 || x >= o[0] + b.x1 || z < o[2] + b.z0 || z >= o[2] + b.z1 || y < o[1] + b.y0 - 16 || y > o[1] + b.y1 + 16) continue;
					const double top = (o[1] + b.y1) / 16.0;
					if (!best || top > *best) best = top;
				}
			return best;
		}

		using TileKey = std::tuple<int, int, int>;  // layer, tx, tz
		constexpr int Offset(int a_layer) { return a_layer * kTile / 2; }

		// For each tile of both layers around (a_cx, a_cz): the most common water surface of its columns (none: no water).
		std::map<TileKey, double> WantedTiles(int a_cx, int a_cz, double a_feetY)
		{
			constexpr int kSide = (2 * kReach + 1) * kTile + kTile / 2;  // layer 1's tiles reach half a tile further
			const int     x0 = (a_cx - kReach) * kTile, z0 = (a_cz - kReach) * kTile;  // blocks
			std::vector<int> column(kSide * kSide, INT_MIN);                         // highest surface, sixteenths
			for (const auto& [key, section] : gWater)
				for (const auto& b : section.boxes) {
					const auto& o = section.origin;
					const int   top = o[1] + b.y1;
					if (std::fabs(top / 16.0 - a_feetY) > kWindow) continue;
					const int bx0 = std::max(FloorDiv(o[0] + b.x0, 16), x0), bx1 = std::min(FloorDiv(o[0] + b.x1 - 1, 16), x0 + kSide - 1);
					const int bz0 = std::max(FloorDiv(o[2] + b.z0, 16), z0), bz1 = std::min(FloorDiv(o[2] + b.z1 - 1, 16), z0 + kSide - 1);
					for (int z = bz0; z <= bz1; ++z)
						for (int x = bx0; x <= bx1; ++x) {
							auto& c = column[(z - z0) * kSide + (x - x0)];
							c = std::max(c, top);
						}
				}
			std::map<TileKey, double> wanted;
			for (int layer = 0; layer < 2; ++layer)
				for (int tz = 0; tz < 2 * kReach + 1; ++tz)
					for (int tx = 0; tx < 2 * kReach + 1; ++tx) {
						std::map<int, int> count;
						const int          sx = tx * kTile + Offset(layer), sz = tz * kTile + Offset(layer);
						for (int z = 0; z < kTile; ++z)
							for (int x = 0; x < kTile; ++x)
								if (const int c = column[(sz + z) * kSide + sx + x]; c != INT_MIN) ++count[c];
						if (count.empty()) continue;
						const auto most = std::max_element(count.begin(), count.end(), [](auto& a, auto& b) { return a.second < b.second; });
						wanted[{ layer, a_cx - kReach + tx, a_cz - kReach + tz }] = most->first / 16.0;
					}
			return wanted;
		}

		// His tile in a layer.
		std::pair<int, int> MyTile(const McSpace::Vec& a_mc, int a_layer)
		{
			return { FloorDiv(a_mc.x - Offset(a_layer), kTile), FloorDiv(a_mc.z - Offset(a_layer), kTile) };
		}

		RE::TESObjectACTI* PieceForm()
		{
			return RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESObjectACTI>(
				kFirstWaterLocalId + RE::FormID((kWideIndex * 5 + kWideIndex) * 5 + kDeepIndex), kPlugin);
		}

		RE::NiPoint3 PlaceOf(int a_layer, int a_tx, int a_tz, double a_top)
		{
			return McSpace::McToSky(a_tx * kTile + Offset(a_layer) + kTile / 2.0, a_top, a_tz * kTile + Offset(a_layer) + kTile / 2.0);
		}

		// Switches piece a_p on over tile (a_layer, a_tx, a_tz) with its surface at a_top.
		bool PlacePiece(RE::PlayerCharacter* a_player, Piece& a_p, int a_layer, int a_tx, int a_tz, double a_top)
		{
			const auto at = PlaceOf(a_layer, a_tx, a_tz, a_top);
			if (auto ref = a_p.handle.get()) {
				// The way 5d-8a moved its pool (and it worked): off, moved, on again.
				if (!ref->IsDisabled()) ref->Disable();
				ref->SetPosition(at);
				ref->Enable(false);
			} else {
				auto* form = PieceForm();
				if (!form) {
					static bool warned = false;
					if (!warned) SKSE::log::error("Minecraft water: the 16 x 16 x 16 water piece is missing; run the importer (--only blocks)");
					warned = true;
					return false;
				}
				a_p.handle = RE::TESDataHandler::GetSingleton()->CreateReferenceAtLocation(form, at, { 0.0f, 0.0f, 0.0f }, a_player->GetParentCell(), nullptr,
					nullptr, nullptr, {}, false, true);  // not persistent
				if (!a_p.handle) {
					SKSE::log::warn("Minecraft water: Skyrim refused to make a water piece; trying again next frame");
					return false;
				}
			}
			a_p.on = true;
			a_p.layer = a_layer;
			a_p.tx = a_tx;
			a_p.tz = a_tz;
			a_p.top = a_top;
			return true;
		}


		// The glide test (TEMPORARY, 0.52), at the end of this file.
		void GlideFrame(RE::PlayerCharacter* a_player, const RE::NiPoint3& a_feet, bool a_skyWater);
		void GlideReport();
		void ClearGlide();

		// 0.54, the joins: each placed water piece has an engine swim box, BGSWaterCollisionManager::bhkPlaceableWater
		// (kept in the reference's ExtraWaterData, as the open-source Water Collision Crash Fix NG reads it). When he
		// leaves one, its NotifyCollidableExited clears his water, and the piece he is already in does not say so again
		// (0.51 test: one lost frame about 2 blocks past every join, Skyrim's own pieces too). So that function is
		// intercepted (Microsoft Detours): after it, every other live piece he is inside is asked to announce what is in
		// it again (RefreshOverlaps: "removes then immediately re-adds every tracked collidable"). UNVERIFIED that this
		// closes the gap, and on which thread the engine calls it (the log says).
		using PlaceableWater = RE::BGSWaterCollisionManager::bhkPlaceableWater;
		struct LivePiece
		{
			PlaceableWater* water;
			float           x, y, half, top;  // Skyrim units
		};
		std::mutex             gLiveLock;
		std::vector<LivePiece> gLive;  // rebuilt every frame by Update (and the glide test)

		using ExitedFn = void (*)(PlaceableWater*, RE::hkpCollidable*);
		ExitedFn                 gExited = nullptr;
		thread_local bool        tRefreshing = false;
		DWORD                    gMainThread = 0;
		std::atomic<std::size_t> gOffThread{ 0 };

		PlaceableWater* PlaceableOf(RE::TESObjectREFR* a_ref)
		{
			auto* data = a_ref ? a_ref->extraList.GetByType<RE::ExtraWaterData>() : nullptr;
			return data && data->unk18 ? static_cast<PlaceableWater*>(data->unk18.get()) : nullptr;
		}

		// 0.56 (second opinion from claude.ai, November 19): the engine seems to keep one current water per actor, last
		// event wins, so leaving piece A clears his water although he is already in piece B. 0.54 (RefreshOverlaps in the
		// exit step) crashed; 0.55 (announce him to B) never ran, since most pieces have no ExtraWaterData. Now: when the
		// player leaves a piece while our own records say he is inside another live piece, the engine's exit is simply not
		// run (swallowed). Real exits (he is in none of our pieces) go through. Swallowed exits are only counted.
		// UNVERIFIED: whether a piece that still lists him after it is switched off causes trouble (crashes are fine for
		// the owner's tests).
		std::atomic<std::size_t> gSwallowed{ 0 }, gPassed{ 0 };

		bool UpdateGuarded(PlaceableWater* a_water, RE::hkTransform& a_out)
		{
			__try {
				a_water->Update();
				a_water->GetTransform(a_out);
				return true;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return false;
			}
		}

		// 0.57: the owner's test of 0.56 showed no exit recognised as the player's (FindCollidableRef never returned him),
		// and the glide test crashed when the phantom was moved. Both are now looked at before acting: every exit while he
		// is inside another live piece is sorted by what left (the player, another reference, or the Havok owner's type
		// name), and the glide test logs the types it finds before it touches anything, inside __try.
		const char* TypeNameGuarded(const void* a_object)
		{
			__try {
				return a_object ? typeid(*static_cast<const RE::hkBaseObject*>(a_object)).name() : "nothing";
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return "unreadable";
			}
		}

		std::mutex                         gKindsLock;
		std::map<std::string, std::size_t> gExitKinds;  // what left a piece while he was inside another, last 5 s

		void HookedExited(PlaceableWater* a_this, RE::hkpCollidable* a_collidable)
		{
			auto* player = RE::PlayerCharacter::GetSingleton();
			if (a_collidable && player) {
				const auto feet = player->GetPosition();
				bool       inside = false;
				{
					std::lock_guard lock(gLiveLock);
					for (const auto& l : gLive)
						if ((!l.water || l.water != a_this) && std::fabs(feet.x - l.x) < l.half && std::fabs(feet.y - l.y) < l.half && feet.z < l.top) inside = true;
				}
				if (inside) {
					auto*             ref = RE::TESHavokUtilities::FindCollidableRef(*a_collidable);
					const std::string kind = ref == player ? std::string("the player") :
					                         ref            ? fmt::format("reference {:08X}", ref->GetFormID()) :
					                                          fmt::format("no reference, Havok owner {}", TypeNameGuarded(a_collidable->GetOwner()));
					{
						std::lock_guard lock(gKindsLock);
						++gExitKinds[kind];
					}
					// The player, or (UNVERIFIED) his character controller's own phantom, which has no reference.
					if (ref == player || (!ref && (kind.find("Char") != std::string::npos || kind.find("char") != std::string::npos))) {
						++gSwallowed;
						if (::GetCurrentThreadId() != gMainThread) ++gOffThread;
						return;
					}
				}
				++gPassed;
			}
			gExited(a_this, a_collidable);
		}

		void AddLive(RE::TESObjectREFR* a_ref, const RE::NiPoint3& a_centre, float a_top, std::size_t& a_missing)
		{
			auto* w = PlaceableOf(a_ref);
			if (!w) ++a_missing;
			gLive.push_back({ w, a_centre.x, a_centre.y, 8.0f * float(McSpace::kUnitsPerBlock), a_top });
		}
		std::size_t gNoSwimBox = 0;  // live pieces whose engine swim box was not found (last frame)


		// The glide test's phantom move, guarded (0.56 crashed here).
		bool SetPositionGuarded(RE::hkpShapePhantom* a_phantom, const RE::hkVector4& a_to)
		{
			__try {
				a_phantom->SetPosition(a_to);
				return true;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return false;
			}
		}

		bool gPhantomLogged = false, gPhantomBroken = false;

		bool MovePhantom(RE::TESObjectREFR* a_ref, const RE::NiPoint3& a_to)
		{
			if (gPhantomBroken) return false;
			auto* root = a_ref->Get3D();
			auto* collision = root ? root->GetCollisionObject() : nullptr;
			auto* body = collision ? collision->body.get() : nullptr;
			auto* object = body ? body->referencedObject.get() : nullptr;
			auto* cell = a_ref->GetParentCell();
			auto* world = cell ? cell->GetbhkWorld() : nullptr;
			if (!gPhantomLogged) {
				gPhantomLogged = true;
				SKSE::log::info("Minecraft water test: the piece's collision: root {}, collision object {}, body {}, Havok object {}, world {}",
					root ? TypeNameGuarded(root) : "none", collision ? TypeNameGuarded(collision) : "none", body ? TypeNameGuarded(body) : "none",
					object ? TypeNameGuarded(object) : "none", world ? "found" : "none");
			}
			if (!object || !world) return false;
			if (std::string_view(TypeNameGuarded(object)).find("ShapePhantom") == std::string_view::npos) {
				gPhantomBroken = true;
				SKSE::log::warn("Minecraft water test: the Havok object is not a shape phantom; not moved");
				return false;
			}
			constexpr float k = 69.99125f;
			world->worldLock.LockForWrite();
			const bool ok = SetPositionGuarded(static_cast<RE::hkpShapePhantom*>(object), RE::hkVector4(a_to.x / k, a_to.y / k, a_to.z / k, 0.0f));
			world->worldLock.UnlockForWrite();
			if (!ok) {
				gPhantomBroken = true;
				SKSE::log::error("Minecraft water test: moving the phantom faulted; not tried again");
			}
			return ok;
		}

		void SwitchOff(Piece& a_p)
		{
			if (auto ref = a_p.handle.get(); ref && !ref->IsDisabled()) ref->Disable();
			a_p.on = false;
		}

		// Brings the pieces in line with the wanted tiles. Keeps every piece that is already right (above all the one he
		// is in); returns false while placements are still waiting (kPerFrame).
		bool Arrange(RE::PlayerCharacter* a_player, const McSpace::Vec& a_mc)
		{
			auto wanted = WantedTiles(gCentreX, gCentreZ, a_mc.y);
			// Pieces already right stay; pieces whose tile left the grid or lost its water are switched off.
			for (auto& p : gPieces) {
				if (!p.on) continue;
				auto it = wanted.find({ p.layer, p.tx, p.tz });
				if (it == wanted.end()) SwitchOff(p);
				else if (std::fabs(it->second - p.top) < 0.05) wanted.erase(it);
			}
			// The rest, nearest to him first: a piece on the same tile with another height is reused there (the only case
			// that moves the piece he is in: Minecraft's water there changed), else a free piece, else a new one.
			std::vector<std::pair<TileKey, double>> todo(wanted.begin(), wanted.end());
			const std::pair<int, int> mine[2] = { MyTile(a_mc, 0), MyTile(a_mc, 1) };
			auto                      distance = [&](const TileKey& t) {
                const auto& [layer, tx, tz] = t;
                return std::abs(tx - mine[layer].first) + std::abs(tz - mine[layer].second);
			};
			std::sort(todo.begin(), todo.end(), [&](auto& a, auto& b) { return distance(a.first) < distance(b.first); });
			for (const auto& [tile, top] : todo) {
				if (gPlacedThisFrame >= kPerFrame) return false;
				const auto& [layer, tx, tz] = tile;
				Piece* use = nullptr;
				for (auto& p : gPieces)
					if (p.on && p.layer == layer && p.tx == tx && p.tz == tz) use = &p;
				for (auto& p : gPieces)
					if (!use && !p.on) use = &p;
				if (!use) use = &gPieces.emplace_back();
				if (!PlacePiece(a_player, *use, layer, tx, tz, top)) return false;
				++gPlacedThisFrame;
				++gPlaced;
				if (distance(tile) == 0) {
					++gPlacedUnderHim;
					gUnderHimThisFrame = true;
				}
			}
			return true;
		}
	}

	void SetSection(RE::PlayerCharacter*, const SectionKey& a_key, const std::array<int, 3>& a_origin, const std::vector<AvatarLink::TerrainBox>& a_water)
	{
		auto it = gWater.find(a_key);
		if (a_water.empty()) {
			if (it == gWater.end()) return;
			gWater.erase(it);
		} else {
			if (it != gWater.end() && it->second.origin == a_origin && it->second.boxes.size() == a_water.size() &&
				std::equal(a_water.begin(), a_water.end(), it->second.boxes.begin(), [](auto& a, auto& b) {
					return a.x0 == b.x0 && a.y0 == b.y0 && a.z0 == b.z0 && a.x1 == b.x1 && a.y1 == b.y1 && a.z1 == b.z1;
				}))
				return;
			gWater[a_key] = Section{ a_origin, a_water };
		}
		gDirty = true;
	}

	void DropSection(const SectionKey& a_key)
	{
		if (gWater.erase(a_key)) gDirty = true;
	}

	void Shift(const RE::NiPoint3& a_delta)
	{
		// The anchor moves by whole sections (16 blocks, one tile): the sections' corners, the tiles and the pieces move
		// back by the same amount (Skyrim y is Minecraft -z). The pieces themselves move too, in this frame.
		const double dx = a_delta.x / McSpace::kUnitsPerBlock, dz = -a_delta.y / McSpace::kUnitsPerBlock;
		for (auto& [key, section] : gWater) {
			section.origin[0] += int(std::lround(dx * 16.0));
			section.origin[2] += int(std::lround(dz * 16.0));
		}
		const int dtx = int(std::lround(dx / kTile)), dtz = int(std::lround(dz / kTile));
		for (auto& p : gPieces) {
			p.tx += dtx;
			p.tz += dtz;
			if (auto ref = p.handle.get(); ref && p.on) {
				ref->Disable();
				ref->SetPosition(PlaceOf(p.layer, p.tx, p.tz, p.top));
				ref->Enable(false);
			}
		}
		if (gCentreX != INT_MIN) {
			gCentreX += dtx;
			gCentreZ += dtz;
		}
	}

	void Update(RE::PlayerCharacter* a_player)
	{
		++gFrames;
		{
			std::lock_guard lock(gLiveLock);
			gLive.clear();
			gNoSwimBox = 0;
			for (auto& p : gPieces)
				if (p.on)
					if (auto ref = p.handle.get()) {
						const auto c = PlaceOf(p.layer, p.tx, p.tz, p.top);
						AddLive(ref.get(), c, c.z, gNoSwimBox);
					}
		}
		gPlacedLastFrame = std::exchange(gPlacedThisFrame, 0);
		gUnderHimLastFrame = std::exchange(gUnderHimThisFrame, false);
		const auto feet = a_player->GetPosition();
		const auto mc = McSpace::SkyToMc(feet);
		const int  myX = FloorDiv(mc.x, kTile), myZ = FloorDiv(mc.z, kTile);

		// The grid follows him tile by tile; it is looked at again when he changes tile, when Minecraft's water changes,
		// and twice a second (his height decides which water counts).
		if (myX != gCentreX || myZ != gCentreZ) {
			gCentreX = myX;
			gCentreZ = myZ;
			gDirty = true;
		}
		if (++gFramesSinceLook >= 30) gDirty = true;
		if (gDirty) {
			gFramesSinceLook = 0;
			gDirty = !Arrange(a_player, mc);
		}

		// The swim log: whenever Skyrim's answer changes, and every second while Minecraft has water at his feet.
		const auto  here = SurfaceAt(mc.x, mc.y, mc.z);
		const bool  swimming = a_player->AsActorState() && a_player->AsActorState()->IsSwimming();
		const float sky = a_player->GetWaterHeight();
		const bool  skyWater = std::isfinite(sky) && sky > -1.0e6f;
		const bool  gap = here && *here - mc.y > 0.3 && !skyWater;  // Minecraft has water over his feet, Skyrim none
		if (here && *here > mc.y) ++gWetFrames;
		if (gap) ++gGapFrames;
		// Crossing from one piece into the next costs Skyrim one frame without water (0.49 log): he would start to fall.
		// For up to kMaxHold frames his height keeps changing the way it did in the water (his swim up or down goes on,
		// gravity is left out), so the crossing does not show; his forward movement is not touched.
		if (gap && (gSkyWaterLastFrame || gHolding > 0) && gHolding < kMaxHold) {
			gLastFeetZ += gLastRise;
			a_player->SetPosition({ feet.x, feet.y, gLastFeetZ }, true);
			++gHolding;
			++gHolds;
		} else {
			if (gHolding == 0 && skyWater) gLastRise = std::clamp(feet.z - gLastFeetZ, -3.0f, 3.0f);
			gHolding = 0;
			gLastFeetZ = feet.z;
		}
		gSkyWaterLastFrame = skyWater;
		GlideFrame(a_player, feet, skyWater);
		static bool lastSwim = false, lastWet = false, lastGap = false;
		static auto next = Clock::now();
		const bool  wet = here.has_value();
		if (swimming != lastSwim || wet != lastWet || gap != lastGap || (wet && Clock::now() >= next)) {
			lastSwim = swimming;
			lastWet = wet;
			lastGap = gap;
			next = Clock::now() + std::chrono::seconds(1);
			int on = 0;
			for (auto& p : gPieces) on += p.on;
			SKSE::log::info("Minecraft water: {}; Minecraft's surface over him {}; Skyrim's water height {}; {} pieces on{}",
				swimming ? "swimming" : "not swimming", here ? fmt::format("{:.2f} blocks above his feet", *here - mc.y) : "none",
				skyWater ? fmt::format("{:.2f} blocks above his feet", (sky - feet.z) / McSpace::kUnitsPerBlock) : "none", on,
				gap ? fmt::format(" - GAP: Minecraft has water here, Skyrim does not (pieces placed this frame {}, last frame {}; the one under him: {})",
						  gPlacedThisFrame, gPlacedLastFrame, gUnderHimThisFrame || gUnderHimLastFrame ? "yes" : "no") :
				      "");
		}

		static auto report = Clock::now() + std::chrono::seconds(5);
		if (Clock::now() < report) return;
		report = Clock::now() + std::chrono::seconds(5);
		GlideReport();
		{
			std::string kinds;
			{
				std::lock_guard lock(gKindsLock);
				for (const auto& [kind, count] : gExitKinds) kinds += fmt::format(" [{}: {}]", kind, count);
				gExitKinds.clear();
			}
			if (gSwallowed || gPassed || !kinds.empty())
				SKSE::log::info("Minecraft water joins, last 5 s: exits skipped {} ({} off the main thread), let through {}; what left a piece while he was inside another:{}",
					gSwallowed.exchange(0), gOffThread.exchange(0), gPassed.exchange(0), kinds.empty() ? " nothing" : kinds);
		}
		if (gWater.empty()) return;
		std::size_t boxes = 0;
		for (const auto& [key, section] : gWater) boxes += section.boxes.size();
		SKSE::log::info("Minecraft water, last 5 s: {} sections with water, {} water boxes; in Minecraft's water {} of {} frames, Skyrim had none in {} of them; {} pieces placed ({} under him), {} pieces made; carried over a border {} frames",
			gWater.size(), boxes, std::exchange(gWetFrames, 0), std::exchange(gFrames, 0), std::exchange(gGapFrames, 0), std::exchange(gPlaced, 0),
			std::exchange(gPlacedUnderHim, 0), gPieces.size(), std::exchange(gHolds, 0));
	}

	void Install()
	{
		gMainThread = ::GetCurrentThreadId();
		gExited = reinterpret_cast<ExitedFn>(REL::RelocationID(31314, 32098).address());  // bhkPlaceableWater::NotifyCollidableExited (CommonLib)
		DetourTransactionBegin();
		DetourUpdateThread(::GetCurrentThread());
		DetourAttach(reinterpret_cast<PVOID*>(&gExited), reinterpret_cast<PVOID>(&HookedExited));
		const LONG result = DetourTransactionCommit();
		SKSE::log::info("Minecraft water: intercepted bhkPlaceableWater::NotifyCollidableExited: {}", result == NO_ERROR ? "ok" : "FAILED");
	}

	void Clear()
	{
		{
			std::lock_guard lock(gLiveLock);
			gLive.clear();
		}
		gWater.clear();
		for (auto& p : gPieces)
			if (auto ref = p.handle.get()) {
				ref->Disable();
				ref->SetDelete(true);
			}
		gPieces.clear();
		ClearGlide();
		gCentreX = gCentreZ = INT_MIN;
		gDirty = true;
		gHolding = 0;
		gSkyWaterLastFrame = false;
	}
}

namespace McWater
{
	namespace
	{
		// TEST (TEMPORARY, 0.52): the glide test (McWater.h TestGlide).
		struct GlideState
		{
			RE::ObjectRefHandle piece;
			bool                on = false, following = false;
			float               surface = 0;   // Skyrim units
			RE::NiPoint3        target;        // where it was last sent
			RE::NiPoint3        followedFrom;  // where he was when it started following
			RE::NiPoint3        placedAt;      // where it was switched on
			RE::NiPointer<RE::BSMultiBoundAABB> area;  // its area in Skyrim's water system (moved with it, 0.53)
			bool                areaWarned = false;
			float               furthest = 0;  // blocks he has taken it from there
			int                 frames = 0;
			std::size_t         inFrames = 0, lostFrames = 0, sends = 0, sendFailures = 0;
		};
		GlideState gGlide;
		constexpr float kHalf = 8.0f * float(McSpace::kUnitsPerBlock);  // our 16 x 16 piece

		// Papyrus ObjectReference.TranslateTo on the piece (the way Skyrim's own movable water moves, UNVERIFIED that it is
		// what Nchardak uses). The piece has no script, so a plain ObjectReference script object is bound to it once.
		bool TranslateTo(RE::TESObjectREFR* a_ref, const RE::NiPoint3& a_to, float a_speed)
		{
			auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
			if (!vm) return false;
			auto*      policy = vm->GetObjectHandlePolicy();
			const auto handle = policy->GetHandleForObject(static_cast<RE::VMTypeID>(RE::FormType::Reference), a_ref);
			if (handle == policy->EmptyHandle()) return false;
			RE::BSTSmartPointer<RE::BSScript::Object> object;
			if (!vm->FindBoundObject(handle, "ObjectReference", object)) {
				if (!vm->CreateObject("ObjectReference", object) || !object) return false;
				vm->GetObjectBindPolicy()->BindObject(object, handle);
			}
			auto* args = RE::MakeFunctionArguments(float(a_to.x), float(a_to.y), float(a_to.z), 0.0f, 0.0f, 0.0f, float(a_speed), 0.0f);
			RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback;
			return vm->DispatchMethodCall(object, "TranslateTo", args, callback);
		}

		void GlideFrame(RE::PlayerCharacter* a_player, const RE::NiPoint3& a_feet, bool a_skyWater)
		{
			if (!gGlide.on) return;
			auto ref = gGlide.piece.get();
			if (!ref) return;
			const auto at = ref->GetPosition();
			const bool inside = std::fabs(a_feet.x - at.x) < kHalf && std::fabs(a_feet.y - at.y) < kHalf &&
			                    a_feet.z < gGlide.surface - 0.3f * float(McSpace::kUnitsPerBlock);
			if (inside && !gGlide.following && a_skyWater) {
				gGlide.following = true;
				gGlide.followedFrom = a_feet;
				SKSE::log::info("Minecraft water test: he is in the gliding piece and Skyrim agrees; from now on it follows him");
			}
			// 0.52's test: TranslateTo moves the drawn water but Skyrim's water system keeps the piece's area (a
			// BSMultiBoundAABB in a TESWaterObject, centre in world coordinates) where it was switched on, so he stopped
			// swimming about one piece-width on. 0.53: that area is found once and its centre moved with the piece.
			if (gGlide.following && !gGlide.area) {
				if (auto* system = RE::TESWaterSystem::GetSingleton()) {
					for (const auto& object : system->waterObjects) {
						if (!object) continue;
						for (const auto& bound : object->multiBounds)
							if (bound && std::fabs(bound->center.x - gGlide.placedAt.x) < 2.0f && std::fabs(bound->center.y - gGlide.placedAt.y) < 2.0f) {
								gGlide.area = bound;
								SKSE::log::info("Minecraft water test: found the piece's water area (centre {:.0f} {:.0f} {:.0f}, size {:.0f} {:.0f} {:.0f}; water height {:.0f}); it moves with the piece from now on",
									bound->center.x, bound->center.y, bound->center.z, bound->size.x, bound->size.y, bound->size.z, -object->plane.constant);
							}
					}
					if (!gGlide.area && !gGlide.areaWarned) {
						gGlide.areaWarned = true;
						SKSE::log::warn("Minecraft water test: the piece's water area was not found in Skyrim's water system ({} water objects)", system->waterObjects.size());
					}
				}
			}
			// 0.56: the swim volume (the piece's own Havok phantom) is moved to him every frame; the drawn piece stays where
			// it was switched on (nobody sees Skyrim's water on a visit: Minecraft draws it). The water area (0.53) follows
			// the phantom. gGlide.target is where the phantom is.
			if (!gGlide.following) return;
			const RE::NiPoint3 to{ a_feet.x, a_feet.y, gGlide.surface };
			if (std::hypot(to.x - gGlide.target.x, to.y - gGlide.target.y) > 0.1f * float(McSpace::kUnitsPerBlock)) {
				if (MovePhantom(ref.get(), to)) {
					gGlide.target = to;
					++gGlide.sends;
				} else ++gGlide.sendFailures;
			}
			const auto& swim = gGlide.target;
			if (gGlide.area) {
				gGlide.area->center.x = swim.x;
				gGlide.area->center.y = swim.y;
			}
			{
				std::lock_guard lock(gLiveLock);
				gLive.push_back({ PlaceableOf(ref.get()), swim.x, swim.y, kHalf, gGlide.surface });
			}
			++gGlide.inFrames;
			++gGlide.frames;
			if (!a_skyWater) {
				++gGlide.lostFrames;
				SKSE::log::info("Minecraft water test: Skyrim has no water for him in the gliding swim box ({:.1f} blocks from its centre; he at {:.0f} {:.0f} {:.0f}, the drawn piece at {:.0f} {:.0f} {:.0f})",
					std::hypot(a_feet.x - swim.x, a_feet.y - swim.y) / float(McSpace::kUnitsPerBlock), a_feet.x, a_feet.y, a_feet.z, at.x, at.y, at.z);
			}
			const float travelled = std::hypot(a_feet.x - gGlide.followedFrom.x, a_feet.y - gGlide.followedFrom.y) / float(McSpace::kUnitsPerBlock);
			gGlide.furthest = std::max(gGlide.furthest, travelled);
		}

		void GlideReport()
		{
			if (!gGlide.on) return;
			SKSE::log::info("Minecraft water test, last 5 s: gliding piece {}; in it {} frames, Skyrim had no water for him in {} of them; sent after him {} times ({} refused); taken up to {:.1f} blocks from where it started following",
				gGlide.following ? "following him" : "waiting for him", std::exchange(gGlide.inFrames, 0), std::exchange(gGlide.lostFrames, 0), std::exchange(gGlide.sends, 0),
				std::exchange(gGlide.sendFailures, 0), gGlide.furthest);
		}

		void ClearGlide()
		{
			if (auto ref = gGlide.piece.get()) {
				ref->Disable();
				ref->SetDelete(true);
			}
			gGlide = {};
		}
	}

	void TestGlide(RE::PlayerCharacter* a_player)
	{
		auto* form = PieceForm();
		if (!form) {
			SKSE::log::error("Minecraft water test: our water piece not found");
			return;
		}
		if (gGlide.on) {
			if (auto ref = gGlide.piece.get(); ref && !ref->IsDisabled()) ref->Disable();
			SKSE::log::info("Minecraft water test: gliding piece off (it went with him up to {:.1f} blocks from where it started following)", gGlide.furthest);
			gGlide.on = gGlide.following = false;
			gGlide.area.reset();
			return;
		}
		// 10 blocks ahead along his facing (its near edge 2 blocks ahead), so he swims into it rather than it appearing
		// around him (0.51: that takes about 50 frames to count).
		const float heading = a_player->GetAngleZ();
		const auto  feet = a_player->GetPosition();
		const float u = float(McSpace::kUnitsPerBlock);
		gGlide.surface = feet.z + 2.0f * u;
		const RE::NiPoint3 at{ feet.x + std::sin(heading) * 10.0f * u, feet.y + std::cos(heading) * 10.0f * u, gGlide.surface };
		if (auto ref = gGlide.piece.get()) {
			if (!ref->IsDisabled()) ref->Disable();
			ref->SetPosition(at);
			ref->Enable(false);
		} else {
			gGlide.piece = RE::TESDataHandler::GetSingleton()->CreateReferenceAtLocation(form, at, { 0.0f, 0.0f, 0.0f }, a_player->GetParentCell(), nullptr,
				nullptr, nullptr, {}, false, true);
			if (!gGlide.piece) {
				SKSE::log::error("Minecraft water test: Skyrim refused the gliding piece");
				return;
			}
		}
		gGlide.on = true;
		gGlide.following = false;
		gGlide.target = at;
		gGlide.placedAt = at;
		gGlide.area.reset();
		gGlide.areaWarned = false;
		gGlide.furthest = 0;
		gGlide.inFrames = gGlide.lostFrames = gGlide.sends = gGlide.sendFailures = 0;
		SKSE::log::info("Minecraft water test: gliding piece (our 16 x 16 x 16) placed 10 blocks ahead, surface 2 blocks above his feet; swim into it");
	}
}
