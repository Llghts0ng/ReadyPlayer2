// Ready Player-2 Skyrim adapter, version 0.8: background mode (Phase 1b), the Steve-block
// feasibility test (BlockTest.cpp), safe home (Travel.cpp; both use temporary test keys), and the
// bridge to the local hub (Bridge.cpp).
//
// Background mode: while Skyrim is not the front window (unfocused or minimized), the plugin
//  - stops Skyrim's XAudio2 audio engine, so no sound is decoded or mixed at all, and starts it again
//    when Skyrim returns, with every sound continuing where it was. The audio device stays open.
//    (Version 0.2 refused new sounds and stopped playing ones instead; Skyrim does not restart music
//    or looping sounds on its own, so they stayed missing after returning. The owner caught this.)
//  - caps the frame rate by making the frame-present call wait, which slows Skyrim's whole main
//    loop (and so its CPU use) to the cap.
// Skyrim must keep running when unfocused: bAlwaysActive=1 in Skyrim.ini [General].
// Present is intercepted with Microsoft Detours (MIT). Addresses come from Address Library.
// The log is Documents\My Games\Skyrim Special Edition\SKSE\ReadyPlayer2.log.

#include <detours/detours.h>

#include "BlockTest.h"
#include "Bridge.h"
#include "Travel.h"

namespace
{
	// Background frame cap. Per the owner's rule (4.11), the cap applies only while nothing from
	// Skyrim is on screen; that is always the case in this phase.
	constexpr double kBackgroundFps = 10.0;

	std::atomic_bool     gBackground{ false };
	std::atomic_uint64_t gBackgroundFrames{ 0 };

	// --- Audio: stop and start Skyrim's XAudio2 engine ------------------------------------------
	RE::IXAudio2* AudioEngine()
	{
		auto* platform = RE::BSAudioManager::QPlatformInstance();
		auto* xaudio = platform ? skyrim_cast<RE::BSXAudio2Audio*>(platform) : nullptr;
		return xaudio ? xaudio->XAudio : nullptr;
	}

	void SetAudioEngine(bool running)
	{
		auto* engine = AudioEngine();
		if (!engine) {
			SKSE::log::error("Skyrim's XAudio2 engine was not found; audio is left running");
			return;
		}
		if (running) {
			const auto result = engine->StartEngine();
			SKSE::log::info("Audio engine started again ({})", result >= 0 ? "ok" : "FAILED");
		} else {
			engine->StopEngine();
			SKSE::log::info("Audio engine stopped: nothing is decoded or mixed");
		}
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

	void InstallFrameCap()
	{
		auto* renderer = RE::BSGraphics::Renderer::GetRendererDataSingleton();
		auto* swapChain = renderer ? renderer->renderWindows[0].swapChain : nullptr;
		if (!swapChain) {
			SKSE::log::error("No swap chain found; the frame cap is not installed");
			return;
		}
		// IDXGISwapChain::Present is entry 8 in the swap chain's function table.
		auto** vtable = *reinterpret_cast<void***>(swapChain);
		gPresent = reinterpret_cast<PresentFn>(vtable[8]);
		DetourTransactionBegin();
		DetourUpdateThread(::GetCurrentThread());
		DetourAttach(reinterpret_cast<PVOID*>(&gPresent), reinterpret_cast<PVOID>(&HookedPresent));
		const LONG result = DetourTransactionCommit();
		SKSE::log::info("Intercepted IDXGISwapChain::Present: {}", result == NO_ERROR ? "ok" : "FAILED");
	}

	// --- Watching front/background ---------------------------------------------------------------
	bool InBackground()
	{
		HWND foreground = ::GetForegroundWindow();
		DWORD foregroundProcess = 0;
		::GetWindowThreadProcessId(foreground, &foregroundProcess);
		return foregroundProcess != ::GetCurrentProcessId();
	}

	// When another program (the hub, during a trip) brings Skyrim back from minimized, Skyrim does not
	// hide and confine the Windows mouse pointer again, so the pointer drifts over the game while the
	// camera turns (owner's report, step 4a). Do what Skyrim does on a normal switch: hide the pointer,
	// keep it inside the window, and center it. Main thread: the pointer's hidden state is per thread.
	void LockCursor(HWND window)
	{
		DWORD windowThread = ::GetWindowThreadProcessId(window, nullptr);
		if (windowThread != ::GetCurrentThreadId())
			SKSE::log::info("Cursor: the window belongs to thread {}, not the main thread {}; hiding may not apply", windowThread, ::GetCurrentThreadId());
		int hidden = 0;
		while (::ShowCursor(FALSE) >= 0 && ++hidden < 50) {}
		RECT client{};
		::GetClientRect(window, &client);
		POINT topLeft{ client.left, client.top }, bottomRight{ client.right, client.bottom };
		::ClientToScreen(window, &topLeft);
		::ClientToScreen(window, &bottomRight);
		RECT screen{ topLeft.x, topLeft.y, bottomRight.x, bottomRight.y };
		::ClipCursor(&screen);
		::SetCursorPos((screen.left + screen.right) / 2, (screen.top + screen.bottom) / 2);
		SKSE::log::info("Cursor: hidden and kept inside the window");
	}

	void SetBackground(bool on)
	{
		gBackground = on;
		// Audio engine calls run on Skyrim's main thread.
		SKSE::GetTaskInterface()->AddTask([on] { SetAudioEngine(!on); });
		if (on) {
			::ClipCursor(nullptr);  // let the pointer go to the other game
		} else if (HWND window = ::GetForegroundWindow()) {
			SKSE::GetTaskInterface()->AddTask([window] { LockCursor(window); });
		}
		if (on) {
			SKSE::log::info("Skyrim is now in the background: background mode on (audio engine stopped, frame cap {} fps)", kBackgroundFps);
		} else {
			SKSE::log::info("Skyrim is now in front: background mode off ({} background frames)", gBackgroundFrames.exchange(0));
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

	Travel::RegisterSaveData();
	SKSE::GetMessagingInterface()->RegisterListener([](SKSE::MessagingInterface::Message* message) {
		if (message->type == SKSE::MessagingInterface::kDataLoaded) {
			InstallFrameCap();
			BlockTest::Install();
			Travel::Install();
			Bridge::Start();
			SKSE::log::info("Game data loaded; background mode switches on whenever Skyrim is not the front window");
			WatchFocus();
		}
	});
	return true;
}
