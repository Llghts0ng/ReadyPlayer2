// Step 5d-8, Minecraft's water as Skyrim water, so the visiting Dragonborn swims the Skyrim way (owner's decision,
// November 18, 2026).
//
// Method since plugin 0.45 (owner's suggestion after the tests of 0.41 to 0.44, November 19: "maybe we should try a new
// technique such as the skycraft one"): no water objects. SkyCraft's way for Steve (Skyrim's water heights sent to
// Minecraft, which treats them as water) mirrored: Minecraft sends each chunk section's water as boxes (bottom to real
// surface, TerrainSender.sectionWater) and Skyrim keeps them as data only.
// - 0.45 called TESObjectREFR::ProcessInWater (virtual 0x9C) each frame: Skyrim ignored it (owner's test: walked through
//   the lake; the water height stayed "none" even right after the call).
// - 0.46: the cell's own water, as Skyrim's sea and many interior pools work (no swim boxes). Our space cell has water
//   (importer: TerrainSpace.cs, Skyrim's interior water type, kept far below), and every frame its height is set to
//   Minecraft's water surface over his column, or far below when there is none. Only he is in this cell, so one height
//   is enough. Restored when the visit ends.
//
// Why not placed water objects (0.41 to 0.44, see docs/research/minecraft-water-in-skyrim.md): one object alone worked
// (5d-8a, and our piece and Skyrim's own Water1024 in 0.43), but pieces made by the hundred had their swim boxes (Havok
// phantoms) thousands of units away from where their water was drawn, and moving or reloading them did not put them right.

#include "McWater.h"

#include "McSpace.h"

namespace McWater
{
	namespace
	{
		using Clock = std::chrono::steady_clock;

		struct Section
		{
			std::array<int, 3>                  origin;  // sixteenths, relative to the anchor (moved by Shift)
			std::vector<AvatarLink::TerrainBox> boxes;
		};
		std::map<SectionKey, Section> gWater;
		std::size_t                   gWetFrames = 0, gFrames = 0, gKeptFrames = 0;
		Clock::time_point             gLastFrame;

		// Minecraft's water surface over his feet (blocks relative to the anchor): the highest box in his column whose
		// bottom is below his feet and whose surface is above them (or just below, so he floats at the surface).
		std::optional<double> SurfaceAt(const McSpace::Vec& a_mc)
		{
			const double x = a_mc.x * 16.0, y = a_mc.y * 16.0, z = a_mc.z * 16.0;
			std::optional<double> best;
			for (const auto& [key, section] : gWater)
				for (const auto& b : section.boxes) {
					const auto& o = section.origin;
					if (x < o[0] + b.x0 || x >= o[0] + b.x1 || z < o[2] + b.z0 || z >= o[2] + b.z1 || y < o[1] + b.y0 - 8 || y > o[1] + b.y1 + 8) continue;
					const double top = (o[1] + b.y1) / 16.0;
					if (!best || top > *best) best = top;
				}
			return best;
		}

		constexpr float kNoWater = -30000.0f;  // importer: TerrainSpace.NoWaterHeight
		RE::TESObjectCELL* gCell = nullptr;    // the space whose water height we move
	}

	void SetSection(RE::PlayerCharacter*, const SectionKey& a_key, const std::array<int, 3>& a_origin, const std::vector<AvatarLink::TerrainBox>& a_water)
	{
		if (a_water.empty()) {
			gWater.erase(a_key);
			return;
		}
		gWater[a_key] = Section{ a_origin, a_water };
	}

	void DropSection(const SectionKey& a_key) { gWater.erase(a_key); }

	void Shift(const RE::NiPoint3& a_delta)
	{
		// The anchor moves by whole sections: the sections' corners move back by the same amount (Skyrim y is Minecraft -z).
		const int dx16 = int(std::lround(a_delta.x / McSpace::kUnitsPerBlock * 16.0)), dz16 = int(std::lround(-a_delta.y / McSpace::kUnitsPerBlock * 16.0));
		for (auto& [key, section] : gWater) {
			section.origin[0] += dx16;
			section.origin[2] += dz16;
		}
	}

	void Update(RE::PlayerCharacter* a_player)
	{
		const auto now = Clock::now();
		const float dt = gLastFrame == Clock::time_point{} ? 0.016f : std::clamp(std::chrono::duration<float>(now - gLastFrame).count(), 0.001f, 0.1f);
		gLastFrame = now;
		++gFrames;

		const auto feet = a_player->GetPosition();
		const auto mc = McSpace::SkyToMc(feet);
		const auto surface = SurfaceAt(mc);
		bool       told = false;
		(void)dt;
		auto* cell = a_player->GetParentCell();
		if (cell && cell->IsInteriorCell()) {
			gCell = cell;
			static bool checked = false;
			if (!checked) {
				checked = true;
				SKSE::log::info("Minecraft water: the space cell {} water (height {:.0f}); its height now follows Minecraft's water under him",
					cell->cellFlags.any(RE::TESObjectCELL::Flag::kHasWater) ? "has" : "has NO (run the importer)", cell->GetRuntimeData().waterHeight);
			}
			cell->cellFlags.set(RE::TESObjectCELL::Flag::kHasWater);
			cell->GetRuntimeData().waterHeight = surface ? float(*surface * McSpace::kUnitsPerBlock) : kNoWater;
			told = surface.has_value();
			if (told) ++gWetFrames;
			// What Skyrim's own lookup now says at his feet (expected: the height just set).
			float h = -std::numeric_limits<float>::max();
			cell->GetWaterHeight(feet, h);
			if (told && std::isfinite(h) && std::fabs(h - float(*surface * McSpace::kUnitsPerBlock)) < 1.0f) ++gKeptFrames;
		}

		// The swim log: when Skyrim's answer changes, and every second while Minecraft has water at his feet.
		const auto& data = a_player->GetActorRuntimeData();
		const bool  inWater = data.boolBits.any(RE::Actor::BOOL_BITS::kInWater);
		const bool  swimming = a_player->AsActorState() && a_player->AsActorState()->IsSwimming();
		const bool  underwater = data.boolFlags.any(RE::Actor::BOOL_FLAGS::kUnderwater);
		static bool lastIn = false, lastSwim = false, lastUnder = false, lastWet = false;
		static auto next = Clock::now();
		const bool  wet = surface.has_value();
		if (inWater != lastIn || swimming != lastSwim || underwater != lastUnder || wet != lastWet || ((inWater || wet) && now >= next)) {
			lastIn = inWater;
			lastSwim = swimming;
			lastUnder = underwater;
			lastWet = wet;
			next = now + std::chrono::seconds(1);
			const float sky = a_player->GetWaterHeight();
			const bool  skyWater = std::isfinite(sky) && sky > -1.0e6f;
			SKSE::log::info("Minecraft water: {}{}{}; Minecraft's surface over him {}{}; Skyrim's water height {}{}",
				inWater ? "in water" : "not in water", swimming ? ", swimming" : "", underwater ? ", head under water" : "",
				surface ? fmt::format("{:.2f} blocks above his feet", *surface - mc.y) : "none", told ? " (set as the cell's water)" : "",
				skyWater ? fmt::format("{:.2f} blocks above his feet (expected the same)", (sky - feet.z) / McSpace::kUnitsPerBlock) : "none",
				wet && !inWater && *surface - mc.y > 0.3 ? " - MISMATCH: Minecraft has water here, Skyrim does not" : "");
		}

		static auto report = now + std::chrono::seconds(5);
		if (now < report) return;
		report = now + std::chrono::seconds(5);
		if (gWater.empty()) return;
		std::size_t boxes = 0;
		for (const auto& [key, section] : gWater) boxes += section.boxes.size();
		SKSE::log::info("Minecraft water, last 5 s: {} sections with water, {} water boxes; the cell's water set to it in {} of {} frames, and Skyrim's own lookup agreed in {}",
			gWater.size(), boxes, std::exchange(gWetFrames, 0), std::exchange(gFrames, 0), std::exchange(gKeptFrames, 0));
	}

	void Clear()
	{
		gWater.clear();
		gLastFrame = {};
		if (gCell) gCell->GetRuntimeData().waterHeight = kNoWater;  // as the importer made it
		gCell = nullptr;
	}
}
