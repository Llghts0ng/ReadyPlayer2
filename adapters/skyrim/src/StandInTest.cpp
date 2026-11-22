// TEMPORARY experiment (owner, November 22, 2026: "go ahead"): why Minecraft-mob stand-ins crash Skyrim whenever they try to
// move (docs/research/dragonborn-combat-in-minecraft.md, "Crash investigation"). Key N places the next test person two metres in
// front of the player and, one second later, makes it stagger (as a hit reaction does), so the place of a crash tells the cause:
//   A: our stand-in record, set up as in a visit (AI off, movement blocked, activation blocked);
//   B: our stand-in record with its AI on (it may walk; E talks to it);
//   C: a vanilla person (a copy of the first one met near the player, remembered), set up as A.
// Run A, B, C in Skyrim's own world, then on Minecraft's terrain (J). Shift+N removes the test people. Each step is logged before it
// happens. All work runs on the main thread (from McBlockCollision's main-loop hook).

#include "StandInTest.h"

#include "SteveControls.h"

namespace StandInTest
{
	namespace
	{
		using Clock = std::chrono::steady_clock;
		constexpr std::uint32_t    kKeyN = 0x31;
		constexpr RE::FormID       kStandInLocalId = 0xE00;
		constexpr std::string_view kPlugin = "ReadyPlayer2.esl";

		std::atomic_int gPresses{ 0 }, gShiftPresses{ 0 };
		int             gNextCase = 0;  // 0 A, 1 B, 2 C
		RE::TESNPC*     gVanilla = nullptr;
		std::vector<RE::ObjectRefHandle> gPlaced;
		struct Pending
		{
			RE::ObjectRefHandle ref;
			char                name;
			Clock::time_point   staggerAt, reportAt;
			bool                staggered = false, reported = false;
		};
		std::vector<Pending> gPending;

		void RememberVanilla(RE::PlayerCharacter* a_player)
		{
			if (gVanilla) return;
			auto* lists = RE::ProcessLists::GetSingleton();
			if (!lists) return;
			for (auto& handle : lists->highActorHandles) {
				auto actor = handle.get();
				if (!actor || actor.get() == a_player || actor->IsDead()) continue;
				if (auto* base = actor->GetActorBase(); base && base->GetFormID() >> 24 != 0xFE) {
					gVanilla = base;
					SKSE::log::info("Stand-in test: vanilla person for case C remembered: {} ({:08X})", base->GetName(), base->GetFormID());
					return;
				}
			}
		}

		void Place(RE::PlayerCharacter* a_player)
		{
			const int   which = gNextCase;
			const char  name = char('A' + which);
			RE::TESNPC* base = which == 2 ? gVanilla : RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESNPC>(kStandInLocalId, kPlugin);
			if (!base) {
				SKSE::log::warn("Stand-in test {}: no base person ({}); press N in Skyrim's own world first", name,
					which == 2 ? "no vanilla person met yet" : "our record is missing");
				return;
			}
			gNextCase = (gNextCase + 1) % 3;
			const auto*  cell = a_player->GetParentCell();
			const bool   space = cell && cell->IsInteriorCell() && cell->GetFormID() >> 24 == 0xFE;  // an ESL cell: ours
			SKSE::log::info("Stand-in test {}: placing {} in {} ({})", name, base->GetName(), cell ? cell->GetName() : "?",
				space ? "our Minecraft space" : "Skyrim's own world");
			const auto placed = a_player->PlaceObjectAtMe(base, false);
			auto*      actor = placed ? placed->As<RE::Actor>() : nullptr;
			if (!actor) {
				SKSE::log::warn("Stand-in test {}: Skyrim refused to place it", name);
				return;
			}
			if (which != 1) {
				actor->EnableAI(false);
				actor->GetActorRuntimeData().boolFlags.set(RE::Actor::BOOL_FLAGS::kMovementBlocked);
				actor->SetActivationBlocked(true);
			}
			const float  heading = a_player->GetAngleZ();
			RE::NiPoint3 pos = a_player->GetPosition();
			pos.x += std::sin(heading) * 140.0f;
			pos.y += std::cos(heading) * 140.0f;
			actor->SetPosition(pos, false);
			SKSE::log::info("Stand-in test {}: placed (AI {}); it will stagger in 1 s", name, which == 1 ? "on" : "off, movement blocked");
			gPlaced.push_back(actor->GetHandle());
			gPending.push_back({ actor->GetHandle(), name, Clock::now() + std::chrono::seconds(1), Clock::now() + std::chrono::seconds(4) });
		}

		void RemoveAll()
		{
			for (auto& handle : gPlaced) {
				if (auto ref = handle.get()) {
					ref->Disable();
					ref->SetDelete(true);
				}
			}
			SKSE::log::info("Stand-in test: {} test people removed", gPlaced.size());
			gPlaced.clear();
			gPending.clear();
			gNextCase = 0;
		}

		class KeySink : public RE::BSTEventSink<RE::InputEvent*>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_events, RE::BSTEventSource<RE::InputEvent*>*) override
			{
				for (auto* e = a_events ? *a_events : nullptr; e; e = e->next) {
					auto* button = e->AsButtonEvent();
					if (!button || button->GetDevice() != RE::INPUT_DEVICE::kKeyboard || !button->IsDown() || button->GetIDCode() != kKeyN ||
						!SteveControls::ForSkyrim(button))
						continue;
					auto*      input = RE::BSInputDeviceManager::GetSingleton();
					auto*      keyboard = input ? input->GetKeyboard() : nullptr;
					const bool shift = keyboard && (keyboard->IsPressed(0x2A) || keyboard->IsPressed(0x36));
					++(shift ? gShiftPresses : gPresses);
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};
	}

	void Install()
	{
		static KeySink sink;
		if (auto* input = RE::BSInputDeviceManager::GetSingleton()) input->AddEventSink(&sink);
		SKSE::log::info("Stand-in test ready (TEMPORARY): N places test person A, B, C in turn; Shift+N removes them");
	}

	void MainThreadFrame()
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!player) return;
		const auto* cell = player->GetParentCell();
		if (cell && !(cell->IsInteriorCell() && cell->GetFormID() >> 24 == 0xFE)) RememberVanilla(player);
		for (int n = gShiftPresses.exchange(0); n > 0; --n) RemoveAll();
		for (int n = gPresses.exchange(0); n > 0; --n) Place(player);
		const auto now = Clock::now();
		for (auto& p : gPending) {
			auto ref = p.ref.get();
			auto* actor = ref ? ref->As<RE::Actor>() : nullptr;
			if (!actor) continue;
			if (!p.staggered && now >= p.staggerAt) {
				p.staggered = true;
				SKSE::log::info("Stand-in test {}: making it stagger now (3D {}, physics body {})", p.name, actor->Is3DLoaded() ? "loaded" : "NOT loaded",
					actor->GetCharController() ? "present" : "MISSING");
				actor->SetGraphVariableFloat("staggerMagnitude", 1.0f);
				actor->NotifyAnimationGraph("staggerStart");
			}
			if (!p.reported && now >= p.reportAt) {
				p.reported = true;
				SKSE::log::info("Stand-in test {}: survived its stagger (3 s later, no crash)", p.name);
			}
		}
	}
}
