// Step 5d-8, Minecraft's water as Skyrim water, so the visiting Dragonborn swims the Skyrim way (owner's decision,
// November 18, 2026; docs/research/minecraft-water-in-skyrim.md).
//
// Method since plugin 0.48 (owner's idea, November 19: "when i walk into water create a single water box that follows me
// in skyrim untill i leave the water in mc"): two of our water pieces (TerrainWater.cs, 16 x 16 blocks, 16 deep; a
// water-shader plane and a swim box on Havok's water layer, the box's top is the surface) follow him. Minecraft sends
// each section's water as boxes (bottom to real surface, TerrainSender.sectionWater), kept here as data only. Whenever
// Minecraft has water within kNear blocks of his feet, one piece is on, centred on him, its top at that water's
// surface. When he gets kRecentre blocks from its centre, or the surface height changes, the other piece is switched on
// at the new spot, and the first is switched off only kHandOver frames later, so there is never a gap.
//
// What the owner's tests showed (November 19): a piece made or switched on by itself always worked (5d-8a; our piece and
// Skyrim's own Water1024 in 0.43; moved while off and switched on again in 5d-8a). Hundreds of pieces covering a lake
// (0.41 to 0.47) mostly worked from 0.47 on, but he fell where pieces had just been made (about a thousand every five
// seconds as new terrain arrived). Telling Skyrim the height without a piece did nothing (0.45 ProcessInWater, 0.46 the
// cell's water height). Pieces are never removed during the visit (modders report crashes when water objects are
// removed while the game runs), only switched off; both are removed when the visit ends.
//
// Known limit: water more than 16 blocks below the surface is not water for him (the piece is 16 deep).

#include "McWater.h"

#include "McSpace.h"

namespace McWater
{
	namespace
	{
		using Clock = std::chrono::steady_clock;
		constexpr std::string_view kPlugin = "ReadyPlayer2.esl";
		constexpr RE::FormID       kFirstWaterLocalId = 0xD00;  // importer: TerrainWater.FirstWaterId, + (x * 5 + y) * 5 + z
		constexpr int              kSizeIndex = 4;              // 16 blocks wide, long and deep
		constexpr int              kNear = 4;                   // water this close (blocks) switches a piece on before he touches it
		constexpr double           kRecentre = 4.0;             // he may move this far from a piece's centre before the other one takes over
		constexpr int              kHandOver = 6;               // frames both pieces are on during a hand-over

		struct Section
		{
			std::array<int, 3>                  origin;  // sixteenths, relative to the anchor (moved by Shift)
			std::vector<AvatarLink::TerrainBox> boxes;
		};
		std::map<SectionKey, Section> gWater;

		struct Follower
		{
			RE::ObjectRefHandle handle;
			bool                on = false;
			double              x = 0, z = 0, top = 0;  // Minecraft blocks relative to the anchor: centre and surface
		};
		Follower    gPiece[2];
		int         gActive = -1;    // the piece that holds the water now (-1: none)
		int         gIncoming = -1;  // the piece taking over (-1: none)
		int         gHandOverFrames = 0;
		std::size_t gHandOvers = 0, gWetFrames = 0, gGapFrames = 0, gFrames = 0;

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

		// The water he is in, or the nearest within kNear blocks: its surface.
		std::optional<double> NearbySurface(const McSpace::Vec& a_mc)
		{
			if (auto here = SurfaceAt(a_mc.x, a_mc.y, a_mc.z)) return here;
			std::optional<double> best;
			double                bestDistance = 1e9;
			for (int dz = -kNear; dz <= kNear; ++dz)
				for (int dx = -kNear; dx <= kNear; ++dx) {
					if (dx == 0 && dz == 0) continue;
					const double d = dx * dx + dz * dz;
					if (d > kNear * kNear || d >= bestDistance) continue;
					if (auto s = SurfaceAt(a_mc.x + dx, a_mc.y, a_mc.z + dz)) {
						best = s;
						bestDistance = d;
					}
				}
			return best;
		}

		RE::TESObjectACTI* PieceForm()
		{
			return RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESObjectACTI>(
				kFirstWaterLocalId + RE::FormID((kSizeIndex * 5 + kSizeIndex) * 5 + kSizeIndex), kPlugin);
		}

		// Switches piece a_i on at (a_x, a_z) with its surface at a_top (Minecraft blocks relative to the anchor).
		bool PlacePiece(RE::PlayerCharacter* a_player, int a_i, double a_x, double a_z, double a_top)
		{
			auto&      f = gPiece[a_i];
			const auto at = McSpace::McToSky(a_x, a_top, a_z);
			if (auto ref = f.handle.get()) {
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
				f.handle = RE::TESDataHandler::GetSingleton()->CreateReferenceAtLocation(form, at, { 0.0f, 0.0f, 0.0f }, a_player->GetParentCell(), nullptr,
					nullptr, nullptr, {}, false, true);  // not persistent
				if (!f.handle) {
					SKSE::log::warn("Minecraft water: Skyrim refused to make a water piece; trying again next frame");
					return false;
				}
			}
			f.on = true;
			f.x = a_x;
			f.z = a_z;
			f.top = a_top;
			return true;
		}

		void SwitchOff(int a_i)
		{
			auto& f = gPiece[a_i];
			if (auto ref = f.handle.get(); ref && !ref->IsDisabled()) ref->Disable();
			f.on = false;
		}
	}

	void SetSection(RE::PlayerCharacter*, const SectionKey& a_key, const std::array<int, 3>& a_origin, const std::vector<AvatarLink::TerrainBox>& a_water)
	{
		if (a_water.empty()) gWater.erase(a_key);
		else gWater[a_key] = Section{ a_origin, a_water };
	}

	void DropSection(const SectionKey& a_key) { gWater.erase(a_key); }

	void Shift(const RE::NiPoint3& a_delta)
	{
		// The anchor moves by whole sections: the sections' corners and the pieces' places move back by the same amount
		// (Skyrim y is Minecraft -z). The pieces themselves move too, in this frame.
		const double dx = a_delta.x / McSpace::kUnitsPerBlock, dz = -a_delta.y / McSpace::kUnitsPerBlock;
		for (auto& [key, section] : gWater) {
			section.origin[0] += int(std::lround(dx * 16.0));
			section.origin[2] += int(std::lround(dz * 16.0));
		}
		for (auto& f : gPiece) {
			f.x += dx;
			f.z += dz;
			if (auto ref = f.handle.get(); ref && f.on) {
				ref->Disable();
				ref->SetPosition(ref->GetPosition() + a_delta);
				ref->Enable(false);
			}
		}
	}

	void Update(RE::PlayerCharacter* a_player)
	{
		++gFrames;
		const auto feet = a_player->GetPosition();
		const auto mc = McSpace::SkyToMc(feet);
		const auto surface = NearbySurface(mc);

		// A hand-over finishes once the new piece has been on for kHandOver frames.
		if (gIncoming >= 0 && ++gHandOverFrames >= kHandOver) {
			if (gActive >= 0) SwitchOff(gActive);
			gActive = gIncoming;
			gIncoming = -1;
		}

		if (!surface) {
			for (int i = 0; i < 2; ++i)
				if (gPiece[i].on) SwitchOff(i);
			gActive = gIncoming = -1;
		} else if (gIncoming < 0) {
			const bool fits = gActive >= 0 && gPiece[gActive].on && std::fabs(mc.x - gPiece[gActive].x) < kRecentre &&
			                  std::fabs(mc.z - gPiece[gActive].z) < kRecentre && std::fabs(gPiece[gActive].top - *surface) < 0.05;
			if (!fits) {
				// Centred on him, on the block grid; the other piece takes over (or the first one starts).
				const int next = gActive >= 0 ? 1 - gActive : 0;
				if (PlacePiece(a_player, next, std::round(mc.x), std::round(mc.z), *surface)) {
					if (gActive < 0) gActive = next;
					else {
						gIncoming = next;
						gHandOverFrames = 0;
						++gHandOvers;
					}
				}
			}
		}

		// The swim log: whenever Skyrim's answer changes, and every second while Minecraft has water at his feet.
		const auto  here = SurfaceAt(mc.x, mc.y, mc.z);
		const bool  swimming = a_player->AsActorState() && a_player->AsActorState()->IsSwimming();
		const float sky = a_player->GetWaterHeight();
		const bool  skyWater = std::isfinite(sky) && sky > -1.0e6f;
		const bool  gap = here && *here - mc.y > 0.3 && !skyWater;  // Minecraft has water over his feet, Skyrim none
		if (here && *here > mc.y) ++gWetFrames;
		if (gap) ++gGapFrames;
		static bool lastSwim = false, lastWet = false, lastGap = false;
		static auto next = Clock::now();
		const bool  wet = here.has_value();
		if (swimming != lastSwim || wet != lastWet || gap != lastGap || (wet && Clock::now() >= next)) {
			lastSwim = swimming;
			lastWet = wet;
			lastGap = gap;
			next = Clock::now() + std::chrono::seconds(1);
			SKSE::log::info("Minecraft water: {}; Minecraft's surface over him {}; Skyrim's water height {}; piece {} on{}",
				swimming ? "swimming" : "not swimming", here ? fmt::format("{:.2f} blocks above his feet", *here - mc.y) : "none",
				skyWater ? fmt::format("{:.2f} blocks above his feet", (sky - feet.z) / McSpace::kUnitsPerBlock) : "none",
				gActive >= 0 ? fmt::format("{}", gActive) : "none", gap ? " - GAP: Minecraft has water here, Skyrim does not" : "");
		}

		static auto report = Clock::now() + std::chrono::seconds(5);
		if (Clock::now() < report) return;
		report = Clock::now() + std::chrono::seconds(5);
		if (gWater.empty()) return;
		std::size_t boxes = 0;
		for (const auto& [key, section] : gWater) boxes += section.boxes.size();
		SKSE::log::info("Minecraft water, last 5 s: {} sections with water, {} water boxes; in Minecraft's water {} of {} frames, Skyrim had none in {} of them; {} hand-overs",
			gWater.size(), boxes, std::exchange(gWetFrames, 0), std::exchange(gFrames, 0), std::exchange(gGapFrames, 0), std::exchange(gHandOvers, 0));
	}

	void Clear()
	{
		gWater.clear();
		for (auto& f : gPiece) {
			if (auto ref = f.handle.get()) {
				ref->Disable();
				ref->SetDelete(true);
			}
			f = {};
		}
		gActive = gIncoming = -1;
	}
}
