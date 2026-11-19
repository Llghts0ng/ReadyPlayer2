// Step 5d-8, Minecraft's water as Skyrim water, so the visiting Dragonborn swims the Skyrim way (owner's decision,
// November 18, 2026; plan confirmed November 19: docs/research/minecraft-water-in-skyrim.md).
//
// Skyrim's own placed water (measured in Skyrim.esm) is an activator with a water type whose mesh holds a water-shader
// plane and an invisible box on Havok's water layer: whoever is inside the box is in water, and the box's top is the
// surface. The importer makes our own set in power-of-two sizes (TerrainWater.cs): local IDs 0xD00 + (x * 5 + y) * 5 + z,
// 2^x by 2^y blocks along Skyrim's x and y, 2^z blocks deep, origin at the centre of the surface.
//
// Modders report crashes when water objects are removed while the game runs (a background thread can still be walking
// Skyrim's list of water objects), so objects are never removed while he plays: an unused one is switched off and moved
// when needed again. They are removed only when the visit ends.
//
// TEST (TEMPORARY, step 5d-8a, P key while on Minecraft's terrain with J): P places a 4 x 4 block pool, 2 blocks deep,
// a few blocks in front of him, standing on the ground (it has no walls: walk into it from the side). P again switches it
// off; P a third time moves the same object in front of him and switches it on (the reuse test). The log says when Skyrim
// counts him in water and swimming, and how deep he is.

#include "McWater.h"

#include "McSpace.h"

namespace McWater
{
	namespace
	{
		using Clock = std::chrono::steady_clock;
		constexpr std::string_view kPlugin = "ReadyPlayer2.esl";
		constexpr RE::FormID       kFirstWaterLocalId = 0xD00;  // importer: TerrainWater.FirstWaterId
		constexpr int              kWaterSizes = 5;             // 1 to 16 blocks

		RE::ObjectRefHandle gPool;
		bool                gPoolOn = false;
		float               gSurfaceZ = 0.0f;  // Skyrim units
		int                 gUses = 0;

		RE::TESObjectACTI* WaterForm(int a_x, int a_y, int a_depth)
		{
			return RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESObjectACTI>(
				kFirstWaterLocalId + RE::FormID((a_x * kWaterSizes + a_y) * kWaterSizes + a_depth), kPlugin);
		}

		// The pool's spot: whole Minecraft blocks, about 4 blocks in front of him, its floor at his feet.
		RE::NiPoint3 PoolSpot(RE::PlayerCharacter* a_player)
		{
			const float  heading = a_player->GetAngleZ();
			auto         ahead = a_player->GetPosition();
			const float  reach = 4.0f * float(McSpace::kUnitsPerBlock);
			ahead.x += std::sin(heading) * reach;
			ahead.y += std::cos(heading) * reach;
			const auto mc = McSpace::SkyToMc(ahead);
			const auto feet = McSpace::SkyToMc(a_player->GetPosition());
			// The 4 x 4 pool's centre on a block corner, so its sides lie on Minecraft's block grid.
			return McSpace::McToSky(std::round(mc.x), std::floor(feet.y + 0.05) + 2.0, std::round(mc.z));
		}

		struct SwimState
		{
			bool  inWater = false, swimming = false, underwater = false;
			float waterZ = -std::numeric_limits<float>::infinity();
		};

		SwimState Read(RE::PlayerCharacter* a_player)
		{
			SwimState s;
			const auto& data = a_player->GetActorRuntimeData();
			s.inWater = data.boolBits.any(RE::Actor::BOOL_BITS::kInWater);
			s.swimming = a_player->AsActorState() && a_player->AsActorState()->IsSwimming();
			s.underwater = data.boolFlags.any(RE::Actor::BOOL_FLAGS::kUnderwater);
			s.waterZ = a_player->GetWaterHeight();  // the water Skyrim says he is in (no game address needed)
			return s;
		}
	}

	void TogglePool(RE::PlayerCharacter* a_player)
	{
		if (auto pool = gPool.get(); pool && gPoolOn) {
			pool->Disable();
			gPoolOn = false;
			SKSE::log::info("Minecraft water: test pool switched off (kept for reuse)");
			return;
		}
		const auto spot = PoolSpot(a_player);
		if (auto pool = gPool.get()) {
			pool->SetPosition(spot);
			pool->Enable(false);
			gPoolOn = true;
			gSurfaceZ = spot.z;
			++gUses;
			SKSE::log::info("Minecraft water: the same test pool moved in front of him and switched on (use {}); surface at Minecraft y {:.2f}", gUses,
				McSpace::SkyToMc(spot).y);
			return;
		}
		auto* form = WaterForm(2, 2, 1);  // 4 x 4 blocks, 2 deep
		if (!form) {
			SKSE::log::error("Minecraft water: water object form missing; run the importer (run-importer.cmd --only blocks)");
			return;
		}
		const auto handle = RE::TESDataHandler::GetSingleton()->CreateReferenceAtLocation(form, spot, { 0.0f, 0.0f, 0.0f }, a_player->GetParentCell(),
			nullptr, nullptr, nullptr, {}, false, true);  // not persistent
		if (!handle) {
			SKSE::log::error("Minecraft water: Skyrim refused to create the test pool");
			return;
		}
		gPool = handle;
		gPoolOn = true;
		gSurfaceZ = spot.z;
		gUses = 1;
		const auto mc = McSpace::SkyToMc(spot);
		auto*      water = form->GetWaterType();
		SKSE::log::info("Minecraft water: test pool placed, 4 x 4 blocks and 2 deep, surface centre at space ({:.0f}, {:.0f}, {:.0f}) = {:.1f} blocks in Minecraft's "
						"terms; water type {}",
			spot.x, spot.y, spot.z, mc.y, water ? water->GetFormEditorID() : "NONE");
	}

	void Update(RE::PlayerCharacter* a_player)
	{
		if (!gPool) return;
		static SwimState  last;
		static bool       first = true;
		static auto       next = Clock::now();
		const auto        s = Read(a_player);
		const bool        changed = first || s.inWater != last.inWater || s.swimming != last.swimming || s.underwater != last.underwater;
		const bool        inside = s.inWater || s.swimming;
		if (!changed && !(inside && Clock::now() >= next)) return;
		first = false;
		last = s;
		next = Clock::now() + std::chrono::seconds(2);
		const float feet = a_player->GetPosition().z;
		const float height = a_player->GetHeight();
		const bool  knownWater = std::isfinite(s.waterZ) && s.waterZ > -1.0e6f;
		SKSE::log::info("Minecraft water: {}{}{}; feet {:.2f} blocks below the pool's surface (body {:.2f} blocks tall{}); Skyrim's water height {}{}",
			s.inWater ? "in water" : "not in water", s.swimming ? ", swimming" : "", s.underwater ? ", head under water" : "",
			(gSurfaceZ - feet) / McSpace::kUnitsPerBlock, height / McSpace::kUnitsPerBlock,
			height > 0.0f ? fmt::format(", {:.0f}% under", std::clamp((gSurfaceZ - feet) / height, 0.0f, 1.0f) * 100.0f) : "",
			knownWater ? fmt::format("{:.2f} blocks above his feet (expected the pool's surface)", (s.waterZ - feet) / McSpace::kUnitsPerBlock) : "none",
			gPoolOn ? "" : " (pool switched off)");
	}

	void Clear()
	{
		if (auto pool = gPool.get()) {
			pool->Disable();
			pool->SetDelete(true);
			SKSE::log::info("Minecraft water: test pool removed (the visit ended)");
		}
		gPool = {};
		gPoolOn = false;
	}
}
