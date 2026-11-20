// Step 5d-8, Minecraft's water as Skyrim water, so the visiting Dragonborn swims the Skyrim way (owner's decision,
// November 18, 2026; docs/research/minecraft-water-in-skyrim.md).
//
// Method since plugin 0.58 (owner's choice, November 19): ONE big swim piece (TerrainWater.cs: 512 x 512 blocks, 64 deep;
// a placed-water activator, the same make-up as Skyrim's own Water1024), centred on the middle of the space. The space
// re-centres him whenever he is 150 blocks out (McBlockCollision kShiftAt), so the piece covers every place he can be:
// he never crosses into or out of another piece while swimming, and the piece does not move when the space re-centres
// (the water height is the same all over it). It is switched on, its top at Minecraft's water surface, as soon as
// Minecraft has water within kNear blocks of his feet, so he walks or swims into it (which Skyrim counts at once); it is
// switched off when he is away from Minecraft's water. Only a different water height moves it: a second piece is
// switched on at the new height and the first switched off kHandOver frames later (one lost frame, measured in 0.48).
// Nobody sees Skyrim's water during a visit (he is played from Minecraft's window, which draws Minecraft's water).
//
// Why (owner's tests, November 19, 0.41 to 0.57): a piece by itself always worked; every join between two pieces cost
// Skyrim one frame of water, Skyrim's own pieces too (0.51 border test), and he dropped a little each time. Grids,
// overlapping layers, a following piece, TranslateTo, moving the water system's area, and hooking the engine's water
// exit (it turned out not to be his) did not remove it. Telling Skyrim a height without a piece did nothing (0.45, 0.46).
// Pieces are switched off, not removed, during a visit (modders report crashes when water is removed mid-game); both are
// removed when the visit ends. Full record: docs/research/minecraft-water-swim-gaps-summary.md.
//
// Known limits: water more than 64 blocks below the surface is not water; next to Minecraft water, a dry spot below its
// surface (a cave or hole within kNear blocks) counts as water while the piece is on.

#include "McWater.h"

#include "McSpace.h"

namespace McWater
{
	namespace
	{
		using Clock = std::chrono::steady_clock;
		constexpr std::string_view kPlugin = "ReadyPlayer2.esl";
		constexpr RE::FormID       kBigWaterLocalId = 0xD80;  // importer: TerrainWater.BigWaterId
		constexpr int              kNear = 3;                 // Minecraft water this close (blocks) switches the piece on
		constexpr int              kHandOver = 6;             // frames both pieces are on when the height changes
		constexpr double           kSameHeight = 0.05;        // blocks
		constexpr double           kNearSurface = 2.5;        // in the water, the height is only changed this close below the surface
		constexpr int              kSteadyFrames = 20;        // and only once the new height has held this long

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
			double              top = 0;  // its surface (Minecraft blocks relative to the anchor)
		};
		Piece       gPiece[2];
		int         gActive = -1, gIncoming = -1, gHandOverFrames = 0, gCandidateFrames = 0;
		double      gCandidate = 0;  // the surface Minecraft has shown lately (blocks), and for how many frames
		std::size_t gWetFrames = 0, gGapFrames = 0, gFrames = 0, gHandOvers = 0, gSwitchedOn = 0;

		// Minecraft's water surface over the column (a_x, a_z) near height a_y (blocks relative to the anchor), or none.
		// Near: his feet between 1 block below the water's bottom and 4 blocks above its surface (so he can fall in).
		std::optional<double> SurfaceAt(double a_x, double a_y, double a_z)
		{
			const double x = a_x * 16.0, y = a_y * 16.0, z = a_z * 16.0;
			std::optional<double> best;
			for (const auto& [key, section] : gWater)
				for (const auto& b : section.boxes) {
					const auto& o = section.origin;
					if (x < o[0] + b.x0 || x >= o[0] + b.x1 || z < o[2] + b.z0 || z >= o[2] + b.z1 || y < o[1] + b.y0 - 16 || y > o[1] + b.y1 + 64) continue;
					const double top = (o[1] + b.y1) / 16.0;
					if (!best || top > *best) best = top;
				}
			return best;
		}

		// The water he is over, or the nearest within kNear blocks: its surface.
		std::optional<double> NearbySurface(const McSpace::Vec& a_mc)
		{
			if (auto here = SurfaceAt(a_mc.x, a_mc.y, a_mc.z)) return here;
			std::optional<double> best;
			double                bestDistance = 1e9;
			for (int dz = -kNear; dz <= kNear; ++dz)
				for (int dx = -kNear; dx <= kNear; ++dx) {
					const double d = dx * dx + dz * dz;
					if ((dx == 0 && dz == 0) || d > kNear * kNear || d >= bestDistance) continue;
					if (auto s = SurfaceAt(a_mc.x + dx, a_mc.y, a_mc.z + dz)) {
						best = s;
						bestDistance = d;
					}
				}
			return best;
		}

		// Switches piece a_i on in the middle of the space with its surface at a_top.
		bool PlacePiece(RE::PlayerCharacter* a_player, int a_i, double a_top)
		{
			auto&      p = gPiece[a_i];
			const auto at = McSpace::McToSky(0.0, a_top, 0.0);
			if (auto ref = p.handle.get()) {
				if (!ref->IsDisabled()) ref->Disable();
				ref->SetPosition(at);
				ref->Enable(false);
			} else {
				auto* form = RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESObjectACTI>(kBigWaterLocalId, kPlugin);
				if (!form) {
					static bool warned = false;
					if (!warned) SKSE::log::error("Minecraft water: the big swim piece is missing; run the importer (--only blocks)");
					warned = true;
					return false;
				}
				p.handle = RE::TESDataHandler::GetSingleton()->CreateReferenceAtLocation(form, at, { 0.0f, 0.0f, 0.0f }, a_player->GetParentCell(), nullptr,
					nullptr, nullptr, {}, false, true);  // not persistent
				if (!p.handle) {
					SKSE::log::warn("Minecraft water: Skyrim refused to make the swim piece; trying again next frame");
					return false;
				}
			}
			p.on = true;
			p.top = a_top;
			++gSwitchedOn;
			SKSE::log::info("Minecraft water: swim piece {} on, surface at {:.2f} blocks (Skyrim height {:.0f})", a_i, a_top, at.z);
			return true;
		}

		void SwitchOff(int a_i)
		{
			auto& p = gPiece[a_i];
			if (auto ref = p.handle.get(); ref && !ref->IsDisabled()) ref->Disable();
			if (p.on) SKSE::log::info("Minecraft water: swim piece {} off", a_i);
			p.on = false;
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
		// The anchor moves by whole sections: the sections' corners move back by the same amount (Skyrim y is Minecraft
		// -z). The swim pieces stay where they are: the same height everywhere, and big enough to hold him after the move.
		const double dx = a_delta.x / McSpace::kUnitsPerBlock, dz = -a_delta.y / McSpace::kUnitsPerBlock;
		for (auto& [key, section] : gWater) {
			section.origin[0] += int(std::lround(dx * 16.0));
			section.origin[2] += int(std::lround(dz * 16.0));
		}
		SKSE::log::info("Minecraft water: the space re-centred; the swim piece stays");
	}

	void Update(RE::PlayerCharacter* a_player)
	{
		++gFrames;
		const auto feet = a_player->GetPosition();
		const auto mc = McSpace::SkyToMc(feet);
		const auto surface = NearbySurface(mc);

		const float sky = a_player->GetWaterHeight();
		const bool  skyWater = std::isfinite(sky) && sky > -1.0e6f;

		// A height change finishes once the new piece has been on for kHandOver frames.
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
			if (gActive < 0 || !gPiece[gActive].on) {
				if (PlacePiece(a_player, 0, *surface)) gActive = 0;
			} else {
				// 0.59 (owner's test of 0.58: a lake with a deep cave; diving, the piece flipped between the lake's height and
				// water 1 block higher, and each change dipped him): out of the water any change is followed at once. In the
				// water the height only matters near the surface, so it changes only while he is within kNearSurface
				// blocks of the higher of the two heights and the new height has held for kSteadyFrames frames.
				const double change = std::fabs(gPiece[gActive].top - *surface);
				if (std::fabs(*surface - gCandidate) > kSameHeight) {
					gCandidate = *surface;
					gCandidateFrames = 0;
				} else ++gCandidateFrames;
				const bool nearTop = std::max(gPiece[gActive].top, *surface) - mc.y < kNearSurface;
				const bool follow = skyWater ? (change > kSameHeight && nearTop && gCandidateFrames >= kSteadyFrames) : change > kSameHeight;
				if (follow) {
					const int next = 1 - gActive;
					if (PlacePiece(a_player, next, *surface)) {
						gIncoming = next;
						gHandOverFrames = 0;
						++gHandOvers;
					}
				}
			}
		}

		// The swim log: whenever Skyrim's answer changes, and every second while Minecraft has water at his feet.
		const auto here = SurfaceAt(mc.x, mc.y, mc.z);
		const bool swimming = a_player->AsActorState() && a_player->AsActorState()->IsSwimming();
		const bool gap = here && *here - mc.y > 0.3 && !skyWater;  // Minecraft has water over his feet, Skyrim none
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
			SKSE::log::info("Minecraft water: {}; Minecraft's surface over him {}; Skyrim's water height {}; {:.0f} blocks from the middle of the space{}",
				swimming ? "swimming" : "not swimming", here ? fmt::format("{:.2f} blocks above his feet", *here - mc.y) : "none",
				skyWater ? fmt::format("{:.2f} blocks above his feet", (sky - feet.z) / McSpace::kUnitsPerBlock) : "none",
				std::hypot(feet.x, feet.y) / McSpace::kUnitsPerBlock, gap ? " - GAP: Minecraft has water here, Skyrim does not" : "");
		}

		static auto report = Clock::now() + std::chrono::seconds(5);
		if (Clock::now() < report) return;
		report = Clock::now() + std::chrono::seconds(5);
		if (gWater.empty()) return;
		SKSE::log::info("Minecraft water, last 5 s: {} sections with water; in Minecraft's water {} of {} frames, Skyrim had none in {} of them; swim piece switched on {} times, {} height changes",
			gWater.size(), std::exchange(gWetFrames, 0), std::exchange(gFrames, 0), std::exchange(gGapFrames, 0), std::exchange(gSwitchedOn, 0),
			std::exchange(gHandOvers, 0));
	}

	void Clear()
	{
		gWater.clear();
		for (auto& p : gPiece) {
			if (auto ref = p.handle.get()) {
				ref->Disable();
				ref->SetDelete(true);
			}
			p = {};
		}
		gActive = gIncoming = -1;
	}
}
