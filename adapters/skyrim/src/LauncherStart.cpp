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

		// Launcher L4b-4: Steve's hidden visitor character (DECIDED, owner, November 28, 2026). Skyrim Together can only
		// connect with a game loaded, and a Steve player may have no Skyrim character, so the first visit makes one: from
		// the main menu, the console's "coc <cell>" starts a new game straight in that cell, without the Helgen opening
		// (the long-known developer way in; UNVERIFIED in this setup until the owner's test). Once the player can move,
		// it is saved under the launcher's name; later visits just load that save. The player never plays it: Steve's
		// body is shown instead (as a trip with Steve does).
		constexpr const char* kVisitorName = "RP2 Visitor";  // Characters.cs in the launcher hides this name
		std::string gPendingVisitor;       // the save name to make, empty when none
		std::string gVisitorCell;
		std::atomic_bool gSavingVisitor{ false };

		void RunConsole(const std::string& command)
		{
			auto* factory = RE::IFormFactory::GetConcreteFormFactoryByType<RE::Script>();
			auto* script = factory ? factory->Create() : nullptr;
			if (!script) {
				SKSE::log::warn("Launcher: could not make a console script for '{}'", command);
				return;
			}
			script->SetCommand(command);
			script->CompileAndRun(nullptr);
			delete script;
		}

		void MakeVisitorNow()
		{
			std::string save, cell;
			{
				std::lock_guard lock(gLock);
				save.swap(gPendingVisitor);
				cell = gVisitorCell;
			}
			if (save.empty()) return;
			std::thread([save, cell] {
				std::this_thread::sleep_for(std::chrono::milliseconds(kSettleMs));
				SKSE::GetTaskInterface()->AddTask([save, cell] {
					auto* player = RE::PlayerCharacter::GetSingleton();
					if (player && player->GetParentCell()) {
						SKSE::log::info("Launcher: a game is already loaded; not making the visitor {}", save);
						return;
					}
					SKSE::log::info("Launcher: making Steve's visitor character: a new game in {} (coc), saved as {}", cell, save);
					{
						std::lock_guard lock(gLock);
						gPendingVisitor = save;  // kept until it is saved (SaveVisitorIfMaking)
					}
					gSavingVisitor = true;
					gWaitingForReady = true;  // a game started by coc may not send SKSE's new-game message
					RunConsole("coc " + cell);
				});
			}).detach();
		}

		/// On the main thread, once the player can move: saves the visitor if one is being made.
		void SaveVisitorIfMaking()
		{
			if (!gSavingVisitor) return;
			gSavingVisitor = false;
			std::string save;
			{
				std::lock_guard lock(gLock);
				save.swap(gPendingVisitor);
			}
			auto* manager = RE::BGSSaveLoadManager::GetSingleton();
			if (save.empty() || !manager) return;
			// Named so the launcher's character screen can leave the visitor (and Skyrim's own autosaves of him) out.
			if (auto* base = RE::PlayerCharacter::GetSingleton()->GetActorBase()) base->SetFullName(kVisitorName);
			SKSE::log::info("Launcher: saving Steve's visitor character ({}) as {}", kVisitorName, save);
			manager->Save(save.c_str());
			Bridge::ReportVisitorSaved(save);
		}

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
					if (event->opening) {
						LoadNow();
						MakeVisitorNow();
					}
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
						SaveVisitorIfMaking();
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

	void MakeVisitorWhenReady(std::string save, std::string cell)
	{
		if (save.empty()) return;
		SKSE::log::info("Launcher: asked to make the visitor {} in {} {}", save, cell, gMainMenuUp ? "now" : "once the main menu opens");
		{
			std::lock_guard lock(gLock);
			gPendingVisitor = std::move(save);
			gVisitorCell = cell.empty() ? "Riverwood" : std::move(cell);
		}
		if (gMainMenuUp) MakeVisitorNow();
	}

	void OnGameLoaded()
	{
		gWaitingForReady = true;
	}
}
