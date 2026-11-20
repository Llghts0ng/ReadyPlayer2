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

		// TEST (TEMPORARY, 0.51): the border test rows (McWater.h TestRow).
		struct TestRowState
		{
			std::vector<RE::ObjectRefHandle> pieces[2];  // [1]: Skyrim's own; kept, switched off when not in use
			bool                             on = false, skyrims = false;
			float                            x0 = 0, x1 = 0, y0 = 0, y1 = 0, surface = 0;  // its area (Skyrim units)
			RE::NiPoint3                     start, step;                                  // from his feet, one piece per step
			std::size_t                      inFrames = 0, lostFrames = 0;
		};
		TestRowState gRow;

		void TestRowFrame(const RE::NiPoint3& a_feet, bool a_skyWater)
		{
			if (!gRow.on) return;
			const bool inside = a_feet.x >= gRow.x0 && a_feet.x <= gRow.x1 && a_feet.y >= gRow.y0 && a_feet.y <= gRow.y1 &&
			                    a_feet.z < gRow.surface - 0.3f * float(McSpace::kUnitsPerBlock);
			if (!inside) return;
			++gRow.inFrames;
			if (a_skyWater) return;
			++gRow.lostFrames;
			const float along = (a_feet - gRow.start).Dot(gRow.step) / gRow.step.SqrLength();
			SKSE::log::info("Minecraft water test: in the row of {} pieces, Skyrim has no water for him at {:.2f} pieces along (a whole number is a border)",
				gRow.skyrims ? "Skyrim's own" : "our", along);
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
		TestRowFrame(feet, skyWater);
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
		if (gRow.on && gRow.inFrames)
			SKSE::log::info("Minecraft water test, last 5 s: in the row of {} pieces {} frames, Skyrim had no water for him in {} of them",
				gRow.skyrims ? "Skyrim's own" : "our", std::exchange(gRow.inFrames, 0), std::exchange(gRow.lostFrames, 0));
		if (gWater.empty()) return;
		std::size_t boxes = 0;
		for (const auto& [key, section] : gWater) boxes += section.boxes.size();
		SKSE::log::info("Minecraft water, last 5 s: {} sections with water, {} water boxes; in Minecraft's water {} of {} frames, Skyrim had none in {} of them; {} pieces placed ({} under him), {} pieces made; carried over a border {} frames",
			gWater.size(), boxes, std::exchange(gWetFrames, 0), std::exchange(gFrames, 0), std::exchange(gGapFrames, 0), std::exchange(gPlaced, 0),
			std::exchange(gPlacedUnderHim, 0), gPieces.size(), std::exchange(gHolds, 0));
	}

	void Clear()
	{
		gWater.clear();
		for (auto& p : gPieces)
			if (auto ref = p.handle.get()) {
				ref->Disable();
				ref->SetDelete(true);
			}
		gPieces.clear();
		for (auto& kind : gRow.pieces)
			for (auto& h : kind)
				if (auto ref = h.get()) {
					ref->Disable();
					ref->SetDelete(true);
				}
		gRow = {};
		gCentreX = gCentreZ = INT_MIN;
		gDirty = true;
		gHolding = 0;
		gSkyWaterLastFrame = false;
	}
}

namespace McWater
{
	void TestRow(RE::PlayerCharacter* a_player, bool a_skyrims)
	{
		constexpr int kCount = 5;
		auto*         form = a_skyrims ? RE::TESForm::LookupByID<RE::TESObjectACTI>(0x0CC7B3) : PieceForm();  // Skyrim.esm Water1024DefaultIntWaistStill
		if (!form) {
			SKSE::log::error("Minecraft water test: {} water piece not found", a_skyrims ? "Skyrim's" : "our");
			return;
		}
		// The other kind's row is switched off: only one row at a time.
		for (auto& kind : gRow.pieces)
			for (auto& h : kind)
				if (auto ref = h.get(); ref && !ref->IsDisabled()) ref->Disable();

		// Its size from its bounds (the game's own numbers, so Skyrim's piece lines up as well as ours).
		const auto& b = form->boundData;
		const float sx = float(b.boundMax.x - b.boundMin.x), sy = float(b.boundMax.y - b.boundMin.y);
		const float cx = (b.boundMax.x + b.boundMin.x) / 2.0f, cy = (b.boundMax.y + b.boundMin.y) / 2.0f;

		// Along his facing, snapped to north, east, south or west (the pieces are not turned).
		const float heading = a_player->GetAngleZ();
		const int   quarter = int(std::lround(heading / 1.5707963f)) & 3;  // 0 north (+y), 1 east (+x), 2 south, 3 west
		const float dx = quarter == 1 ? 1.0f : quarter == 3 ? -1.0f : 0.0f, dy = quarter == 0 ? 1.0f : quarter == 2 ? -1.0f : 0.0f;
		const auto  feet = a_player->GetPosition();
		const float surface = feet.z + 2.0f * float(McSpace::kUnitsPerBlock);
		const float length = dx != 0 ? sx : sy;
		gRow.step = { dx * length, dy * length, 0.0f };
		gRow.start = feet;  // he stands at the middle of the first piece's back half: centre half a piece ahead
		auto& kind = gRow.pieces[a_skyrims ? 1 : 0];
		for (int i = 0; i < kCount; ++i) {
			const RE::NiPoint3 centre = feet + gRow.step * (i + 0.25f);
			const RE::NiPoint3 at{ centre.x - cx, centre.y - cy, surface - float(b.boundMax.z) };
			if (i < int(kind.size())) {
				if (auto ref = kind[i].get()) {
					if (!ref->IsDisabled()) ref->Disable();
					ref->SetPosition(at);
					ref->Enable(false);
					continue;
				}
			}
			auto handle = RE::TESDataHandler::GetSingleton()->CreateReferenceAtLocation(form, at, { 0.0f, 0.0f, 0.0f }, a_player->GetParentCell(), nullptr,
				nullptr, nullptr, {}, false, true);
			if (!handle) {
				SKSE::log::error("Minecraft water test: Skyrim refused piece {} of the row", i + 1);
				return;
			}
			if (i < int(kind.size())) kind[i] = handle;
			else kind.push_back(handle);
		}
		const RE::NiPoint3 a = feet - gRow.step * 0.25f, z = feet + gRow.step * (kCount - 0.25f);
		const float        halfAcross = (dx != 0 ? sy : sx) / 2.0f;
		gRow.x0 = std::min(a.x, z.x) - (dx != 0 ? 0 : halfAcross);
		gRow.x1 = std::max(a.x, z.x) + (dx != 0 ? 0 : halfAcross);
		gRow.y0 = std::min(a.y, z.y) - (dy != 0 ? 0 : halfAcross);
		gRow.y1 = std::max(a.y, z.y) + (dy != 0 ? 0 : halfAcross);
		gRow.surface = surface;
		gRow.on = true;
		gRow.skyrims = a_skyrims;
		gRow.inFrames = gRow.lostFrames = 0;
		SKSE::log::info("Minecraft water test: a row of {} {} pieces ({:.0f} x {:.0f} units each, bounds z {} to {}) laid {} from his feet, surface 2 blocks above them; borders at 0.75, 1.75, 2.75 and 3.75 pieces along",
			kCount, a_skyrims ? "Skyrim's own Water1024" : "our 16 x 16 x 16", sx, sy, b.boundMin.z, b.boundMax.z,
			quarter == 0 ? "north" : quarter == 1 ? "east" : quarter == 2 ? "south" : "west");
	}
}
