// Step 5d-8, Minecraft's water as Skyrim water, so the visiting Dragonborn swims the Skyrim way (owner's decision,
// November 18, 2026; plan DECIDED November 19: docs/research/minecraft-water-in-skyrim.md).
//
// Skyrim's own placed water (measured in Skyrim.esm) is an activator with a water type whose mesh holds a water-shader
// plane and an invisible box on Havok's water layer: whoever is inside the box is in water, and the box's top is the
// surface. The importer makes our own set in power-of-two sizes (TerrainWater.cs): local IDs 0xD00 + (x * 5 + y) * 5 + z,
// 2^x by 2^y blocks along Skyrim's x and y, 2^z blocks deep, origin at the centre of the surface. 5d-8a (owner's test,
// November 19, plugin 0.40) confirmed one such object in our space: in water and swimming inside, Skyrim's water height
// exactly its top, dry when switched off, and the same object moved and switched on again worked.
//
// Step 5d-8b: Minecraft sends each section's water with its blocks (TerrainSender.sectionWater): boxes from the bottom
// of a run of water up to its real surface, so every box's top is a true surface. Each box is covered exactly sideways
// (at most 2 pieces per side, overlapping) and from its surface down, the depth rounded up to the next size (the extra
// reaches into the ground under the water; water over air, such as a waterfall's edge, is a known small error). A box
// deeper than 16 blocks gets a second layer below.
//
// Owner's tests (November 19): a piece made on its own always worked (5d-8a; our piece and Skyrim's own Water1024 in
// 0.43, next to 1,026 lake pieces), but lake pieces made by the hundred in one frame never did (0.41 to 0.44). Telling
// Skyrim the height without objects did nothing (0.45 ProcessInWater, 0.46 the cell's water height). So since 0.47 the
// pieces are made a few a frame, nearest to him first (suspected cause: making them in bulk; UNVERIFIED).
//
// Modders report crashes when water objects are removed while the game runs (a background thread can still be walking
// Skyrim's list of water objects), so objects are never removed while he plays: an unused one is switched off and kept,
// and moved and switched on when a piece of the same size is needed. They are removed only when the visit ends.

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
		constexpr std::size_t      kMaxObjects = 6000;

		struct Placed
		{
			AvatarLink::TerrainBox           box;
			std::vector<RE::ObjectRefHandle> objects;
			bool                             placed = false;  // every piece exists
		};
		struct Section
		{
			std::array<int, 3>  origin;  // sixteenths, relative to the anchor (moved by Shift)
			std::vector<Placed> boxes;
		};
		std::map<SectionKey, Section>                         gWater;
		std::map<RE::FormID, std::vector<RE::ObjectRefHandle>> gFree;  // switched off, kept for reuse
		std::size_t                                           gActive = 0, gFreeCount = 0, gCreated = 0, gReused = 0, gRefused = 0;
		// New or reused pieces whose swim box is checked once loaded (and put right if it is not where the piece is).
		struct Check
		{
			RE::ObjectRefHandle handle;
			int                 tries = 0;
			bool                test = false;  // a P test pool
		};
		std::vector<Check> gChecks;
		std::size_t        gPhantomOk = 0, gPhantomGaveUp = 0, gWaiting = 0;

		RE::TESObjectACTI* WaterForm(int a_x, int a_y, int a_depth)
		{
			return RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESObjectACTI>(
				kFirstWaterLocalId + RE::FormID((a_x * kWaterSizes + a_y) * kWaterSizes + a_depth), kPlugin);
		}

		// Whole blocks [a_from, a_to) (in sixteenths, multiples of 16) as pieces of 2^k blocks: (start in sixteenths, k).
		void Cover(int a_from, int a_to, std::vector<std::pair<int, int>>& a_out)
		{
			a_out.clear();
			const int length = (a_to - a_from) / 16;
			if (length <= 0) return;
			constexpr int kMax = 1 << (kWaterSizes - 1);
			if (length > kMax) {
				for (int at = a_from; at < a_to; at += kMax * 16) a_out.emplace_back(std::min(at, a_to - kMax * 16), kWaterSizes - 1);
				return;
			}
			int k = 0;
			while ((2 << k) <= length) ++k;
			a_out.emplace_back(a_from, k);
			if ((1 << k) < length) a_out.emplace_back(a_to - (1 << k) * 16, k);
		}

		// The smallest size index whose depth (blocks) holds a_depth16 sixteenths.
		int DepthIndex(int a_depth16)
		{
			int k = 0;
			while (k < kWaterSizes - 1 && (1 << k) * 16 < a_depth16) ++k;
			return k;
		}

		RE::ObjectRefHandle Take(RE::TESObjectACTI* a_form, const RE::NiPoint3& a_at, RE::TESObjectCELL* a_cell)
		{
			auto& free = gFree[a_form->GetFormID()];
			while (!free.empty()) {
				const auto handle = free.back();
				free.pop_back();
				--gFreeCount;
				if (auto ref = handle.get()) {
					ref->SetPosition(a_at);
					ref->Enable(false);
					++gReused;
					gChecks.push_back({ handle });
					return handle;
				}
			}
			const auto handle = RE::TESDataHandler::GetSingleton()->CreateReferenceAtLocation(a_form, a_at, { 0.0f, 0.0f, 0.0f }, a_cell, nullptr, nullptr,
				nullptr, {}, false, true);  // not persistent
			if (handle) {
				++gCreated;
				gChecks.push_back({ handle });
			}
			return handle;
		}

		void Give(const RE::ObjectRefHandle& a_handle)
		{
			auto ref = a_handle.get();
			if (!ref) return;
			ref->Disable();
			if (auto* base = ref->GetBaseObject()) {
				gFree[base->GetFormID()].push_back(a_handle);
				++gFreeCount;
			}
			if (gActive > 0) --gActive;
		}

		// One water box as pieces. True when every piece exists; otherwise the pieces made go back to the free list.
		bool PlaceBox(RE::PlayerCharacter* a_player, const std::array<int, 3>& a_o, const AvatarLink::TerrainBox& a_box, std::vector<RE::ObjectRefHandle>& a_out)
		{
			static std::vector<std::pair<int, int>> px, pz;
			const auto& b = a_box;
			Cover(a_o[0] + b.x0, a_o[0] + b.x1, px);  // Skyrim x = Minecraft x
			Cover(a_o[2] + b.z0, a_o[2] + b.z1, pz);  // Skyrim y = Minecraft -z (the pieces are square about their centre)
			const int bottom = a_o[1] + b.y0;
			auto*     cell = a_player->GetParentCell();
			for (int top = a_o[1] + b.y1; top > bottom; top -= (1 << (kWaterSizes - 1)) * 16) {
				const int depth = DepthIndex(top - bottom);
				for (const auto& [sx, kx] : px)
					for (const auto& [sz, kz] : pz) {
						auto* form = WaterForm(kx, kz, depth);
						RE::ObjectRefHandle handle;
						if (form && gActive < kMaxObjects) handle = Take(form, McSpace::McToSky((sx + (1 << kx) * 8) / 16.0, top / 16.0, (sz + (1 << kz) * 8) / 16.0), cell);
						if (!handle) {
							++gRefused;
							static Clock::time_point lastLog;
							if (Clock::now() - lastLog > std::chrono::seconds(5)) {
								lastLog = Clock::now();
								SKSE::log::warn("Minecraft water: a water piece could not be made ({}); {} active now", !form ? "form missing; run the importer" :
									gActive >= kMaxObjects ? "over the limit" : "Skyrim refused it", gActive);
							}
							for (const auto& h : a_out) Give(h);
							a_out.clear();
							return false;
						}
						a_out.push_back(handle);
						++gActive;
					}
			}
			return true;
		}

		bool SameBox(const AvatarLink::TerrainBox& a, const AvatarLink::TerrainBox& b) { return std::memcmp(&a, &b, sizeof(a)) == 0; }

		// Minecraft's water surface over his feet from what was sent (blocks relative to the anchor), or none, and the box.
		std::optional<double> SurfaceAt(const McSpace::Vec& a_mc, const Placed** a_box = nullptr)
		{
			const double x = a_mc.x * 16.0, y = a_mc.y * 16.0, z = a_mc.z * 16.0;
			std::optional<double> best;
			for (const auto& [key, section] : gWater)
				for (const auto& placed : section.boxes) {
					const auto& b = placed.box;
					const auto& o = section.origin;
					if (x < o[0] + b.x0 || x >= o[0] + b.x1 || z < o[2] + b.z0 || z >= o[2] + b.z1 || y < o[1] + b.y0 - 32 || y > o[1] + b.y1) continue;
					const double top = (o[1] + b.y1) / 16.0;
					if (!best || top > *best) {
						best = top;
						if (a_box) *a_box = &placed;
					}
				}
			return best;
		}

		// The swim box (Havok phantom) of a loaded piece: whether it is in Havok's world, and how far (Skyrim units) it is
		// from the piece. Owner's tests of 0.41 to 0.43: pieces made by the hundred were drawn in place but never wet him,
		// while pools made one at a time did (suspected: the phantom went into Havok before the piece reached its spot).
		struct Phantom
		{
			bool  found = false, inWorld = false;
			float off = 0.0f;
		};
		Phantom PhantomOf(RE::TESObjectREFR* a_ref)
		{
			Phantom p;
			auto* node = a_ref ? a_ref->Get3D() : nullptr;
			auto* co = node ? skyrim_cast<RE::bhkNiCollisionObject*>(node->collisionObject.get()) : nullptr;
			auto* body = co ? co->body.get() : nullptr;
			auto* phantom = body ? static_cast<RE::hkpShapePhantom*>(body->referencedObject.get()) : nullptr;
			if (!phantom) return p;
			p.found = true;
			p.inWorld = phantom->world != nullptr;
			alignas(16) float t[4];
			_mm_store_ps(t, phantom->motionState.transform.translation.quad);
			const auto at = a_ref->GetPosition();
			constexpr float kHavokToSkyrim = 69.99125f;
			p.off = RE::NiPoint3(t[0] * kHavokToSkyrim - at.x, t[1] * kHavokToSkyrim - at.y, t[2] * kHavokToSkyrim - at.z).Length();
			return p;
		}

		// Pieces drawn (3D loaded) and with their swim box (collision object) among a_list.
		std::pair<std::size_t, std::size_t> Loaded(const std::vector<RE::ObjectRefHandle>& a_list)
		{
			std::size_t drawn = 0, swim = 0;
			for (const auto& h : a_list)
				if (auto ref = h.get())
					if (auto* node = ref->Get3D()) {
						++drawn;
						if (node->collisionObject) ++swim;
					}
			return { drawn, swim };
		}
	}

	namespace
	{
		std::vector<RE::ObjectRefHandle> gTestPools;

		// What Skyrim's water system has registered: one water object per kind of water and height, each with the areas
		// (multibounds) of the pieces in it (CommonLib's TESWaterSystem; the game address is UNVERIFIED for 1.6.1170).
		void LogWaterSystem(const char* a_when)
		{
			auto* system = RE::TESWaterSystem::GetSingleton();
			if (!system) {
				SKSE::log::warn("Minecraft water system ({}): not found", a_when);
				return;
			}
			std::size_t areas = 0;
			std::string first;
			int         listed = 0;
			for (const auto& object : system->waterObjects) {
				if (!object) continue;
				areas += object->multiBounds.size();
				if (listed++ < 8)
					first += fmt::format(" [height {:.0f}, {} areas, {}]", -object->plane.constant, object->multiBounds.size(),
						object->waterType ? fmt::format("{:08X}", object->waterType->GetFormID()) : "no type");
			}
			auto* player = RE::PlayerCharacter::GetSingleton();
			SKSE::log::info("Minecraft water system ({}): enabled {}, {} water objects, {} areas, active groups {}, player under water {}, its last water cell is {}the space; first:{}",
				a_when, system->enabled, system->waterObjects.size(), areas, system->activeWaterGroups, system->playerUnderwater,
				player && system->lastWaterCell == player->GetParentCell() ? "" : "NOT ", first);
		}
	}

	void TestPool(RE::PlayerCharacter* a_player, bool a_skyrims)
	{
		const float heading = a_player->GetAngleZ();
		auto        spot = a_player->GetPosition();
		spot.x += std::sin(heading) * 4.0f * float(McSpace::kUnitsPerBlock);
		spot.y += std::cos(heading) * 4.0f * float(McSpace::kUnitsPerBlock);
		spot.z = a_player->GetPosition().z + 2.0f * float(McSpace::kUnitsPerBlock);  // its surface 2 blocks above his feet
		RE::TESBoundObject* form = a_skyrims ? static_cast<RE::TESBoundObject*>(RE::TESForm::LookupByID<RE::TESObjectACTI>(0x0CC7B3))  // Skyrim.esm Water1024DefaultIntWaistStill
		                                     : WaterForm(2, 2, 1);
		if (!form) {
			SKSE::log::error("Minecraft water test: {} water piece not found", a_skyrims ? "Skyrim's" : "our");
			return;
		}
		const auto handle = RE::TESDataHandler::GetSingleton()->CreateReferenceAtLocation(form, spot, { 0.0f, 0.0f, 0.0f }, a_player->GetParentCell(), nullptr,
			nullptr, nullptr, {}, false, true);
		if (!handle) {
			SKSE::log::error("Minecraft water test: Skyrim refused the pool");
			return;
		}
		gTestPools.push_back(handle);
		gChecks.push_back({ handle, 0, true });
		SKSE::log::info("Minecraft water test: {} placed 4 blocks in front of him, surface 2 blocks above his feet (walk in, then send the log)",
			a_skyrims ? "Skyrim's own Water1024 piece (about 14.6 blocks wide)" : "our 4 x 4 x 2 piece (as in 5d-8a)");
		LogWaterSystem("test pool placed");
	}

	void SetSection(RE::PlayerCharacter* a_player, const SectionKey& a_key, const std::array<int, 3>& a_origin, const std::vector<AvatarLink::TerrainBox>& a_water)
	{
		auto it = gWater.find(a_key);
		if (it == gWater.end()) {
			if (a_water.empty()) return;
			it = gWater.emplace(a_key, Section{ a_origin, {} }).first;
		}
		Section&            section = it->second;
		std::vector<Placed> old = std::move(section.boxes);
		std::vector<bool>   kept(old.size(), false);
		section.boxes.clear();
		section.origin = a_origin;
		for (const auto& b : a_water) {
			bool found = false;
			for (std::size_t j = 0; j < old.size() && !found; ++j) {
				if (kept[j] || !SameBox(old[j].box, b)) continue;
				kept[j] = found = true;
				section.boxes.push_back(std::move(old[j]));
			}
			if (found) continue;
			Placed placed{ b, {} };
			placed.placed = false;  // made by Update, a few pieces a frame, nearest first (0.47)
			section.boxes.push_back(std::move(placed));
		}
		for (std::size_t j = 0; j < old.size(); ++j)
			if (!kept[j])
				for (const auto& h : old[j].objects) Give(h);
		if (section.boxes.empty()) gWater.erase(it);
	}

	void DropSection(const SectionKey& a_key)
	{
		auto it = gWater.find(a_key);
		if (it == gWater.end()) return;
		for (const auto& placed : it->second.boxes)
			for (const auto& h : placed.objects) Give(h);
		gWater.erase(it);
	}

	void Shift(const RE::NiPoint3& a_delta)
	{
		// The anchor moves by whole sections: the sections' corners move back by the same amount (Skyrim y is Minecraft -z).
		const int dx16 = int(std::lround(a_delta.x / McSpace::kUnitsPerBlock * 16.0)), dz16 = int(std::lround(-a_delta.y / McSpace::kUnitsPerBlock * 16.0));
		for (auto& [key, section] : gWater) {
			section.origin[0] += dx16;
			section.origin[2] += dz16;
			for (const auto& placed : section.boxes)
				for (const auto& h : placed.objects)
					if (auto ref = h.get()) ref->SetPosition(ref->GetPosition() + a_delta);
		}
	}

	void Update(RE::PlayerCharacter* a_player)
	{
		// Swim boxes of new pieces, once loaded: only measured and logged since 0.47 (0.44 moved, then switched off and on
		// every piece whose reading looked wrong, which made the water flicker; and the reading itself is checked against
		// the P test pool, which is known to work). Up to 200 a frame.
		int checks = 200;
		std::erase_if(gChecks, [&](Check& c) {
			if (checks <= 0) return false;
			auto ref = c.handle.get();
			if (!ref || ref->IsDisabled()) return true;
			if (!ref->Get3D()) return false;  // not loaded yet
			--checks;
			const auto p = PhantomOf(ref.get());
			if (!p.found && c.tries++ < 30) return false;  // the phantom may come a few frames after the 3D
			if (c.test)
				SKSE::log::info("Minecraft water test: the pool's swim box is {}", !p.found ? "missing" : fmt::format("{}in Havok's world, {:.0f} units from the pool", p.inWorld ? "" : "NOT ", p.off));
			if (p.found && p.inWorld && p.off < 5.0f) ++gPhantomOk;
			else {
				++gPhantomGaveUp;
				static int logged = 0;
				if (logged++ < 5)
					SKSE::log::warn("Minecraft water: a swim box reads {}", !p.found ? "missing" : fmt::format("{}in Havok's world, {:.0f} units from its piece", p.inWorld ? "" : "NOT ", p.off));
			}
			return true;
		});

		// Owner's tests of 0.41 to 0.44: a piece made on its own always worked, pieces made by the hundred in one frame never
		// did. Since 0.47 at most kPiecesPerFrame new pieces a frame, the boxes nearest to him first.
		constexpr int kPiecesPerFrame = 4;
		std::size_t   unplaced = 0;
		std::vector<std::pair<double, std::pair<Section*, Placed*>>> waiting;
		const auto    me = McSpace::SkyToMc(a_player->GetPosition());
		for (auto& [key, section] : gWater)
			for (auto& placed : section.boxes) {
				if (placed.placed) continue;
				++unplaced;
				const auto& b = placed.box;
				const double cx = (section.origin[0] + (b.x0 + b.x1) / 2.0) / 16.0 - me.x, cy = (section.origin[1] + b.y1) / 16.0 - me.y,
							 cz = (section.origin[2] + (b.z0 + b.z1) / 2.0) / 16.0 - me.z;
				waiting.push_back({ cx * cx + cy * cy + cz * cz, { &section, &placed } });
			}
		std::sort(waiting.begin(), waiting.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
		const std::size_t before = gCreated + gReused;
		for (auto& [distance, which] : waiting) {
			if (gCreated + gReused - before >= kPiecesPerFrame) break;
			auto& [section, placed] = which;
			placed->placed = PlaceBox(a_player, section->origin, placed->box, placed->objects);
			if (placed->placed) --unplaced;
		}
		gWaiting = unplaced;

		// The swim log: when Skyrim's answer changes, and every 2 s while he is in water.
		const auto& data = a_player->GetActorRuntimeData();
		const bool  inWater = data.boolBits.any(RE::Actor::BOOL_BITS::kInWater);
		const bool  swimming = a_player->AsActorState() && a_player->AsActorState()->IsSwimming();
		const bool  underwater = data.boolFlags.any(RE::Actor::BOOL_FLAGS::kUnderwater);
		static bool lastIn = false, lastSwim = false, lastUnder = false, lastWet = false;
		static auto next = Clock::now();
		const auto  feet = a_player->GetPosition();
		const auto  mc = McSpace::SkyToMc(feet);
		const Placed* box = nullptr;
		const auto  surface = SurfaceAt(mc, &box);
		const bool  wet = surface && *surface > mc.y;  // Minecraft has water at his feet
		const bool  changed = inWater != lastIn || swimming != lastSwim || underwater != lastUnder || wet != lastWet;
		// Owner's test of 0.41: he fell through a lake to his death and Skyrim never said "in water", so every second while
		// Minecraft has water at his feet the log says what Skyrim thinks and whether the water pieces there have loaded.
		if (changed || ((inWater || swimming || wet) && Clock::now() >= next)) {
			lastIn = inWater;
			lastSwim = swimming;
			lastUnder = underwater;
			lastWet = wet;
			next = Clock::now() + std::chrono::seconds(1);
			const float sky = a_player->GetWaterHeight();
			const bool  skyWater = std::isfinite(sky) && sky > -1.0e6f;
			std::string pieces;
			if (box) {
				const auto [drawn, swim] = Loaded(box->objects);
				const auto& b = box->box;
				std::string where;
				for (const auto& h : box->objects)
					if (auto ref = h.get()) {
						const auto p = PhantomOf(ref.get());
						where += !p.found ? " [no phantom]" : fmt::format(" [{}in Havok's world, {:.0f} units from the piece]", p.inWorld ? "" : "NOT ", p.off);
					}
				pieces = fmt::format("; its box {} x {} x {} sixteenths has {} pieces ({} drawn, {} with their swim box){}; swim boxes:{}", b.x1 - b.x0, b.y1 - b.y0,
					b.z1 - b.z0, box->objects.size(), drawn, swim, box->placed ? "" : ", NOT all made", where);
			}
			SKSE::log::info("Minecraft water: {}{}{}; Minecraft's surface over him {}; Skyrim's water height {}{}{}",
				inWater ? "in water" : "not in water", swimming ? ", swimming" : "", underwater ? ", head under water" : "",
				surface ? fmt::format("{:.2f} blocks above his feet", *surface - mc.y) : "none",
				skyWater ? fmt::format("{:.2f} blocks above his feet (expected the same)", (sky - feet.z) / McSpace::kUnitsPerBlock) : "none", pieces,
				wet && !inWater ? " - MISMATCH: Minecraft has water here, Skyrim does not" : "");
		}

		static auto report = Clock::now() + std::chrono::seconds(5);
		if (Clock::now() < report) return;
		report = Clock::now() + std::chrono::seconds(5);
		if (gWater.empty() && gCreated == 0) return;
		std::size_t boxes = 0, drawn = 0, swim = 0;
		for (const auto& [key, section] : gWater)
			for (const auto& placed : section.boxes) {
				++boxes;
				const auto [d, s] = Loaded(placed.objects);
				drawn += d;
				swim += s;
			}
		SKSE::log::info("Minecraft water, last 5 s: {} sections with water, {} water boxes, {} pieces on ({} drawn, {} with their swim box), {} kept off for reuse; {} created, {} reused{}",
			gWater.size(), boxes, gActive, drawn, swim, gFreeCount, std::exchange(gCreated, 0), std::exchange(gReused, 0),
			gRefused ? fmt::format("; {} pieces refused, {} boxes still not made", std::exchange(gRefused, 0), unplaced) : "");
		SKSE::log::info("Minecraft water, last 5 s: swim boxes read in place {}, read off their piece {}, {} still to check; {} water boxes waiting to be made (4 pieces a frame)",
			std::exchange(gPhantomOk, 0), std::exchange(gPhantomGaveUp, 0), gChecks.size(), gWaiting);
		LogWaterSystem("every 5 s");
	}

	void Clear()
	{
		std::size_t removed = 0;
		auto        remove = [&](const RE::ObjectRefHandle& a_handle) {
            if (auto ref = a_handle.get()) {
                ref->Disable();
                ref->SetDelete(true);
                ++removed;
            }
		};
		for (const auto& [key, section] : gWater)
			for (const auto& placed : section.boxes)
				for (const auto& h : placed.objects) remove(h);
		for (const auto& [form, list] : gFree)
			for (const auto& h : list) remove(h);
		for (const auto& h : gTestPools) remove(h);
		gTestPools.clear();
		gChecks.clear();
		gWater.clear();
		gFree.clear();
		gActive = gFreeCount = 0;
		if (removed) SKSE::log::info("Minecraft water: {} water objects removed (the visit ended)", removed);
	}
}
