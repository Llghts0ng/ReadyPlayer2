// TEMPORARY experiment (owner, November 22, 2026: "go ahead"): why Minecraft-mob stand-ins crash Skyrim whenever they try to
// move (docs/research/dragonborn-combat-in-minecraft.md, "Crash investigation"). Key N places the next test person two metres in
// front of the player and, one second later, makes it stagger (as a hit reaction does), so the place of a crash tells the cause:
//   A: our stand-in record, set up as in a visit (AI off, movement blocked, activation blocked);
//   B: our stand-in record with its AI on (it may walk; E talks to it);
//   C: a vanilla person (a copy of the first one met near the player, remembered), set up as A.
// Run A, B, C in Skyrim's own world, then on Minecraft's terrain (J). Shift+N removes the test people. Each step is logged before it
// happens. All work runs on the main thread (from McBlockCollision's main-loop hook). Shift+N: see RemoveOne.

#include "StandInTest.h"

#include "DragonbornControls.h"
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

		// Owner's test of 0.94: A, B and C all survived their stagger in Skyrim's own world, but Shift+N (Disable then SetDelete on
		// all three in one frame) crashed in the stand-in's movement controller. Since 0.95 Shift+N removes ONE person per press,
		// the last placed first (C, the vanilla one, then B, then A), with Disable only (no delete), logged before it happens.
		void RemoveOne()
		{
			if (gPlaced.empty()) {
				SKSE::log::info("Stand-in test: no test people left");
				gNextCase = 0;
				return;
			}
			const auto handle = gPlaced.back();
			gPlaced.pop_back();
			auto ref = handle.get();
			if (!ref) {
				SKSE::log::info("Stand-in test: that person was already gone");
				return;
			}
			auto*      actor = ref->As<RE::Actor>();
			const auto name = actor && actor->GetActorBase() ? actor->GetActorBase()->GetName() : "?";
			SKSE::log::info("Stand-in test: removing {} now (Disable only, no delete)", name);
			ref->Disable();
			SKSE::log::info("Stand-in test: {} disabled (if the game is still running, Disable alone is safe)", name);
			std::erase_if(gPending, [&](const Pending& p) { return p.ref == handle; });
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
					// Shift from the real keyboard, or forwarded from Minecraft's window (owner, November 22: Shift+N did not work there).
						const bool shift = (keyboard && (keyboard->IsPressed(0x2A) || keyboard->IsPressed(0x36))) || DragonbornControls::KeyHeld(0x2A) || DragonbornControls::KeyHeld(0x36);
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
		SKSE::log::info("Stand-in test ready (TEMPORARY): N places test person A, B, C in turn; Shift+N disables the last one placed");
	}

	void MainThreadFrame()
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!player) return;
		const auto* cell = player->GetParentCell();
		if (cell && !(cell->IsInteriorCell() && cell->GetFormID() >> 24 == 0xFE)) RememberVanilla(player);
		for (int n = gShiftPresses.exchange(0); n > 0; --n) RemoveOne();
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
