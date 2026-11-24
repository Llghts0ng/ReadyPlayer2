// The launcher's start straight into the world, Skyrim's side (launcher step L2b; protocol/launcher-adapter.md,
// sections 3 and 4).
//
// 1. Load the picked save: the hub sends "start" with a save name (without ".ess") as soon as Skyrim connects, which is
//    at "data loaded", before the main menu. We keep it, and once the main menu has opened (a game can only be loaded
//    from there) and settled for a moment, we load it with Skyrim's own save manager on the main thread.
// 2. Say "ready": after any game loads (or a new game starts), we wait until the player can move: no loading or main
//    menu open, the player's body (3D) loaded, and their cell attached. Then the bridge sends "ready" once.
//
// UNVERIFIED until the owner's test: that BGSSaveLoadManager::Load takes the name without ".ess" (as the console's
// "load" does), and that a short wait after the main menu opens is enough.

#include "LauncherStart.h"
#include "Bridge.h"

namespace LauncherStart
{
	namespace
	{
		constexpr auto kSettleMs = 1500;  // after the main menu opens, before loading

		std::mutex gLock;
		std::string gPendingSave;          // the save to load once the main menu is up
		std::atomic_bool gMainMenuUp{ false };
		std::atomic_bool gWaitingForReady{ false };

		void LoadNow()
		{
			std::string save;
			{
				std::lock_guard lock(gLock);
				save.swap(gPendingSave);
			}
			if (save.empty()) return;
			std::thread([save] {
				std::this_thread::sleep_for(std::chrono::milliseconds(kSettleMs));
				SKSE::GetTaskInterface()->AddTask([save] {
					auto* player = RE::PlayerCharacter::GetSingleton();
					if (player && player->GetParentCell()) {
						SKSE::log::info("Launcher: a game is already loaded; not loading {}", save);
						return;
					}
					auto* manager = RE::BGSSaveLoadManager::GetSingleton();
					if (!manager) {
						SKSE::log::warn("Launcher: Skyrim's save manager is not there; cannot load {}", save);
						return;
					}
					SKSE::log::info("Launcher: loading the picked save {}", save);
					manager->Load(save.c_str());
				});
			}).detach();
		}

		class MenuSink final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
			{
				if (event && event->menuName == RE::MainMenu::MENU_NAME) {
					gMainMenuUp = event->opening;
					if (event->opening) LoadNow();
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};

		bool PlayerCanMove()
		{
			auto* ui = RE::UI::GetSingleton();
			auto* player = RE::PlayerCharacter::GetSingleton();
			if (!ui || !player) return false;
			if (ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME) || ui->IsMenuOpen(RE::MainMenu::MENU_NAME)) return false;
			auto* cell = player->GetParentCell();
			return player->Get3D() && cell && cell->IsAttached();
		}

		// One watcher thread for the whole game: it asks the main thread four times a second while a load is waiting.
		void WatchForReady()
		{
			std::thread([] {
				while (true) {
					std::this_thread::sleep_for(std::chrono::milliseconds(250));
					if (!gWaitingForReady) continue;
					SKSE::GetTaskInterface()->AddTask([] {
						if (!gWaitingForReady || !PlayerCanMove()) return;
						gWaitingForReady = false;
						SKSE::log::info("Launcher: ready (in the world, able to move)");
						Bridge::ReportReady();
					});
				}
			}).detach();
		}
	}

	void Install()
	{
		static MenuSink sink;
		if (auto* ui = RE::UI::GetSingleton()) ui->AddEventSink<RE::MenuOpenCloseEvent>(&sink);
		WatchForReady();
	}

	void LoadWhenReady(std::string save)
	{
		if (save.empty()) return;
		SKSE::log::info("Launcher: asked to load {} {}", save, gMainMenuUp ? "now" : "once the main menu opens");
		{
			std::lock_guard lock(gLock);
			gPendingSave = std::move(save);
		}
		if (gMainMenuUp) LoadNow();
	}

	void OnGameLoaded()
	{
		gWaitingForReady = true;
	}
}
