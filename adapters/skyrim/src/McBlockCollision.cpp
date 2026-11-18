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
// The boxes are visible (sampled stone, tiled) so the owner can compare the shapes with Minecraft. Do not save during
// the test (the return spot is only kept in memory).

#include "McBlockCollision.h"

#include "AvatarLink.h"
#include "McSpace.h"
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
				}
				break;
			case State::kIn:
				{
					static auto next = Clock::now();
					if (Clock::now() < next) break;
					next = Clock::now() + std::chrono::seconds(5);
					const auto  p = a_player->GetPosition();
					auto*       controller = a_player->GetCharController();
					const bool  standing = controller && controller->flags.any(RE::CHARACTER_FLAGS::kSupport);
					const auto  mc = McSpace::SkyToMc(p);
					SKSE::log::info("Minecraft terrain, last 5 s: feet at Minecraft ({:.2f}, {:.2f}, {:.2f}), {}", mc.x + gStart.anchorX, mc.y + gStart.anchorY,
						mc.z + gStart.anchorZ, standing ? "standing" : "in the air");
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
					if (gState == State::kIdle) Begin(player);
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
