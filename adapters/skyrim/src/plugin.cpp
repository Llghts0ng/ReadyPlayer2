// Ready Player-2 Skyrim adapter, version 0.2: Phase 1b, step 3b (master design 4.11).
//
// Background mode: while Skyrim is not the front window (unfocused or minimized), the plugin
//  - refuses every new sound request at the source (BSSoundHandle::Play and ::FadeInPlay), so nothing
//    is loaded, decoded, or mixed, and stops the sounds already playing once, when Skyrim goes back;
//  - caps the frame rate by making the frame-present call wait, which slows Skyrim's whole main
//    loop (and so its CPU use) to the cap. The audio device itself is never removed.
// Skyrim must keep running when unfocused: bAlwaysActive=1 in Skyrim.ini [General].
// Functions are intercepted with Microsoft Detours (MIT). Addresses come from Address Library.
// The log is Documents\My Games\Skyrim Special Edition\SKSE\ReadyPlayer2.log.

#include <detours/detours.h>

namespace
{
	// Background frame cap. Per the owner's rule (4.11), the cap applies only while nothing from
	// Skyrim is on screen; that is always the case in this phase.
	constexpr double kBackgroundFps = 10.0;

	std::atomic_bool gBackground{ false };
	std::atomic_uint64_t gBlockedSounds{ 0 };
	std::atomic_uint64_t gBackgroundFrames{ 0 };

	// --- Sound: refuse new sounds while in the background --------------------------------------
	using PlayFn = bool (*)(RE::BSSoundHandle*);
	using FadeInPlayFn = bool (*)(RE::BSSoundHandle*, std::uint16_t);
	PlayFn       gPlay = nullptr;
	FadeInPlayFn gFadeInPlay = nullptr;

	bool HookedPlay(RE::BSSoundHandle* handle)
	{
		if (gBackground) {
			++gBlockedSounds;
			return false;
		}
		return gPlay(handle);
	}

	bool HookedFadeInPlay(RE::BSSoundHandle* handle, std::uint16_t fadeTimeMs)
	{
		if (gBackground) {
			++gBlockedSounds;
			return false;
		}
		return gFadeInPlay(handle, fadeTimeMs);
	}

	// --- Frame cap: wait in Present while in the background ------------------------------------
	using PresentFn = long (*)(void* swapChain, unsigned int syncInterval, unsigned int flags);
	PresentFn gPresent = nullptr;

	long HookedPresent(void* swapChain, unsigned int syncInterval, unsigned int flags)
	{
		static auto lastFrame = std::chrono::steady_clock::now();
		if (gBackground) {
			++gBackgroundFrames;
			const auto period = std::chrono::duration<double>(1.0 / kBackgroundFps);
			const auto due = lastFrame + std::chrono::duration_cast<std::chrono::steady_clock::duration>(period);
			const auto now = std::chrono::steady_clock::now();
			if (now < due) {
				::Sleep(static_cast<DWORD>(std::chrono::duration_cast<std::chrono::milliseconds>(due - now).count()));
			}
		}
		lastFrame = std::chrono::steady_clock::now();
		return gPresent(swapChain, syncInterval, flags);
	}

	template <class Fn>
	bool Attach(Fn& original, Fn replacement, const char* name)
	{
		DetourTransactionBegin();
		DetourUpdateThread(::GetCurrentThread());
		DetourAttach(reinterpret_cast<PVOID*>(&original), reinterpret_cast<PVOID>(replacement));
		const LONG result = DetourTransactionCommit();
		SKSE::log::info("Intercepted {}: {}", name, result == NO_ERROR ? "ok" : "FAILED");
		return result == NO_ERROR;
	}

	void InstallHooks()
	{
		gPlay = reinterpret_cast<PlayFn>(REL::Relocation<std::uintptr_t>{ RELOCATION_ID(66355, 67616) }.address());
		gFadeInPlay = reinterpret_cast<FadeInPlayFn>(REL::Relocation<std::uintptr_t>{ RELOCATION_ID(66384, 67645) }.address());
		Attach(gPlay, &HookedPlay, "BSSoundHandle::Play");
		Attach(gFadeInPlay, &HookedFadeInPlay, "BSSoundHandle::FadeInPlay");

		auto* renderer = RE::BSGraphics::Renderer::GetRendererDataSingleton();
		auto* swapChain = renderer ? renderer->renderWindows[0].swapChain : nullptr;
		if (!swapChain) {
			SKSE::log::error("No swap chain found; the frame cap is not installed");
			return;
		}
		// IDXGISwapChain::Present is entry 8 in the swap chain's function table.
		auto** vtable = *reinterpret_cast<void***>(swapChain);
		gPresent = reinterpret_cast<PresentFn>(vtable[8]);
		Attach(gPresent, &HookedPresent, "IDXGISwapChain::Present");
	}

	// --- Watching front/background ---------------------------------------------------------------
	bool InBackground()
	{
		HWND foreground = ::GetForegroundWindow();
		DWORD foregroundProcess = 0;
		::GetWindowThreadProcessId(foreground, &foregroundProcess);
		return foregroundProcess != ::GetCurrentProcessId();
	}

	void SetBackground(bool on)
	{
		gBackground = on;
		if (on) {
			// Stop what is already playing, once, on Skyrim's main thread.
			SKSE::GetTaskInterface()->AddTask([] {
				if (auto* audio = RE::BSAudioManager::GetSingleton()) audio->StopAllSounds();
			});
			SKSE::log::info("Skyrim is now in the background: background mode on (new sounds refused, frame cap {} fps)", kBackgroundFps);
		} else {
			SKSE::log::info("Skyrim is now in front: background mode off ({} sounds refused, {} background frames)",
				gBlockedSounds.exchange(0), gBackgroundFrames.exchange(0));
		}
	}

	void WatchFocus()
	{
		std::thread([] {
			bool last = false;
			while (true) {
				bool now = InBackground();
				if (now != last) {
					SetBackground(now);
					last = now;
				}
				std::this_thread::sleep_for(std::chrono::milliseconds(250));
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
			InstallHooks();
			SKSE::log::info("Game data loaded; background mode switches on whenever Skyrim is not the front window");
			WatchFocus();
		}
	});
	return true;
}
