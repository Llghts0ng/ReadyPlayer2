// Ready Player-2 Skyrim adapter, version 0.1: Phase 1b, step 3a.
// Proves that our SKSE plugin loads in the owner's Skyrim (1.7.104) and writes a log.
// The log is Documents\My Games\Skyrim Special Edition\SKSE\ReadyPlayer2.log.
// It also logs when Skyrim's window goes into or out of the background (unfocused or
// minimized), which is when background mode (master design 4.11) will switch on in step 3b.

namespace
{
	bool InBackground()
	{
		HWND window = ::GetActiveWindow();
		HWND foreground = ::GetForegroundWindow();
		DWORD foregroundProcess = 0;
		::GetWindowThreadProcessId(foreground, &foregroundProcess);
		bool minimized = window != nullptr && ::IsIconic(window);
		return minimized || foregroundProcess != ::GetCurrentProcessId();
	}

	// Checks once a second on its own thread and logs each change. Read-only: it changes nothing yet.
	void WatchFocus()
	{
		std::thread([] {
			bool last = false;
			while (true) {
				bool now = InBackground();
				if (now != last) {
					SKSE::log::info("Skyrim is now {}", now ? "in the background" : "in front");
					last = now;
				}
				std::this_thread::sleep_for(std::chrono::seconds(1));
			}
		}).detach();
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* skse)
{
	SKSE::Init(skse);
	const auto runtime = REL::Module::get().version();
	SKSE::log::info("Ready Player-2 {} loaded in Skyrim {}", SKSE::GetPluginVersion().string(), runtime.string());

	SKSE::GetMessagingInterface()->RegisterListener([](SKSE::MessagingInterface::Message* message) {
		if (message->type == SKSE::MessagingInterface::kDataLoaded) {
			SKSE::log::info("Game data loaded; watching whether Skyrim is in front or in the background");
			WatchFocus();
		}
	});
	return true;
}
