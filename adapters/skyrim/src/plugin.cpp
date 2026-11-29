// Ready Player-2 Skyrim adapter, version 0.12: background mode (Phase 1b), the Steve-block
// feasibility test (BlockTest.cpp), safe home (Travel.cpp; both use temporary test keys), the
// bridge to the local hub (Bridge.cpp), the pose-streaming go/no-go test (PoseTest.cpp, U key), the avatar link (AvatarLink.cpp, step 5b), and being Steve in Skyrim (SteveControls.cpp, Overlay.cpp, step 5e-1), and Minecraft movement for Steve (StevePuppet.cpp, SkyrimCollision.cpp, step 5e-4).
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

#include "AvatarLink.h"
#include "AvatarRender.h"
#include "BlockTest.h"
#include "Overlay.h"
#include "Bridge.h"
#include "LauncherStart.h"
#include "PoseTest.h"
#include "PoseSender.h"
#include "GltfAvatar.h"
#include "SteveCamera.h"
#include "McBlockCollision.h"
#include "McMobs.h"
#include "DragonbornControls.h"
#include "SkyrimInterface.h"
#include "StandInTest.h"
#include "SteveCombat.h"
#include "SteveControls.h"
#include "SteveSounds.h"
#include "StevePuppet.h"
#include "StrCompat.h"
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

	// --- Full speed while the Dragonborn visits another game ------------------------------------
	// While Minecraft draws him, Skyrim's window is behind Minecraft's, and Skyrim ran at about 21 fps (owner's test,
	// November 24, 2026: 211 poses in 10 s), so his body and Minecraft's camera moved in visible steps. Windows 11 slows
	// processes whose window cannot be seen: it ignores their timer-resolution requests (every short wait becomes ~16 ms)
	// and may run them on efficiency settings (power throttling). Both are opted out of while the visit runs, and back
	// in afterwards. UNVERIFIED that this was the cause: the timing log below (every 10 s during a visit) shows it.
	void SetFullSpeed(bool on)
	{
		// SetProcessInformation is looked up at runtime: the project builds for an older Windows API level, where the
		// headers hide it (it exists since Windows 8; the timer flag is honoured since Windows 11).
		using SetInfoFn = BOOL(WINAPI*)(HANDLE, int, LPVOID, DWORD);
		static const auto setInfo = reinterpret_cast<SetInfoFn>(::GetProcAddress(::GetModuleHandleW(L"kernel32.dll"), "SetProcessInformation"));
		constexpr int kProcessPowerThrottling = 4;  // PROCESS_INFORMATION_CLASS::ProcessPowerThrottling
		struct
		{
			ULONG Version, ControlMask, StateMask;
		} state{ 1, 0, 0 };  // PROCESS_POWER_THROTTLING_STATE, version 1
		if (on) state.ControlMask = 0x1 | 0x4;  // EXECUTION_SPEED | IGNORE_TIMER_RESOLUTION, state 0: never throttle
		// Off: nothing under control, so Windows decides again.
		const BOOL ok = setInfo && setInfo(::GetCurrentProcess(), kProcessPowerThrottling, &state, sizeof(state));
		SKSE::log::info("Visit speed: Windows' background throttling {} ({})", on ? "turned off while Minecraft draws him" : "back to normal",
			ok ? "ok" : "FAILED");
	}

	struct VisitTiming
	{
		std::uint32_t frames = 0;
		double        presentMs = 0, maxFrameMs = 0;
		std::chrono::steady_clock::time_point since = std::chrono::steady_clock::now();
	} gVisitTiming;

	void NoteVisitFrame(double frameMs, double presentMs)
	{
		auto& t = gVisitTiming;
		++t.frames;
		t.presentMs += presentMs;
		t.maxFrameMs = (std::max)(t.maxFrameMs, frameMs);
		const auto now = std::chrono::steady_clock::now();
		const double seconds = std::chrono::duration<double>(now - t.since).count();
		if (seconds < 10.0) return;
		SKSE::log::info("Visit speed: {:.1f} fps over {:.0f} s ({}, vsync {}), {:.1f} ms per frame in Present, slowest frame {:.0f} ms",
			t.frames / seconds, seconds, gBackground ? "Skyrim behind" : "Skyrim in front", gBackground ? "off" : "as set", t.presentMs / (std::max)(1u, t.frames), t.maxFrameMs);
		t = VisitTiming{};
	}

	long HookedPresent(void* swapChain, unsigned int syncInterval, unsigned int flags)
	{
		static auto lastFrame = std::chrono::steady_clock::now();
		static bool fullSpeed = false;
		const bool visiting = PoseSender::WantsFullRate();
		if (visiting != fullSpeed) {
			fullSpeed = visiting;
			SetFullSpeed(visiting);
			gVisitTiming = VisitTiming{};
		}
		AvatarLink::Frame();  // step 5b: read what Minecraft sent this frame
		PoseSender::Frame();  // step 5d-3: the Dragonborn's pose for Minecraft, while it wants it
		McBlockCollision::PublishVisit();  // his place and facing from the same frame as that pose (5d-6a)
		GltfAvatar::Frame();  // step 5d-5: Steve's body by the shared method, while he is shown (Y)
		SteveControls::Frame();  // step 5e-1: who gets the keys this frame; Skyrim's HUD gives way to Minecraft's
		Overlay::Draw(swapChain);  // step 5e-1: Minecraft's HUD and menus on top of Skyrim's picture
		SkyrimInterface::Frame(static_cast<IDXGISwapChain*>(swapChain));  // step 6c-1: the Dragonborn's interface goes to Minecraft while he visits
		if (gBackground && !PoseTest::WantsFullRate() && !PoseSender::WantsFullRate()) {
			++gBackgroundFrames;
			const auto period = std::chrono::duration<double>(1.0 / kBackgroundFps);
			const auto due = lastFrame + std::chrono::duration_cast<std::chrono::steady_clock::duration>(period);
			const auto now = std::chrono::steady_clock::now();
			if (now < due) {
				::Sleep(static_cast<DWORD>(std::chrono::duration_cast<std::chrono::milliseconds>(due - now).count()));
			}
		}
		const auto presentStart = std::chrono::steady_clock::now();
		const double frameMs = std::chrono::duration<double, std::milli>(presentStart - lastFrame).count();
		lastFrame = presentStart;
		// 1.0.12's log (owner's test, November 24): behind Minecraft, 30 ms of each 47 ms frame was spent in Present. While
		// Minecraft draws him and Skyrim's picture is hidden, Skyrim does not wait for the screen's refresh (vsync off);
		// the "Visit speed" log shows whether that wait was the cause.
		const unsigned int interval = (visiting && gBackground) ? 0 : syncInterval;
		const long result = gPresent(swapChain, interval, flags);
		if (visiting)
			NoteVisitFrame(frameMs, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - presentStart).count());
		return result;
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

	void SetBackground(bool on)
	{
		gBackground = on;
		// Audio engine calls run on Skyrim's main thread.
		SKSE::GetTaskInterface()->AddTask([on] { SetAudioEngine(!on); });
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
				AvatarLink::SetSkyrimFront(!now);  // step 5e-1: Minecraft only takes Skyrim's input while Skyrim is in front
				SteveControls::SetFront(!now);
				DragonbornControls::SetFront(!now);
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
	// One trampoline for every hook written through it (Main::RenderWorld, the main-loop update, up to 4 camera calls, up to
	// 8 item-menu call sites: at most 196 bytes), set up first. It used to be set up only once Main::RenderWorld's call was
	// found; under CSVO another mod has taken that call, so Steve's camera hook then found no trampoline and the game
	// stopped with "Failed to handle allocation request" (owner's test, November 28, 2026). Early is also when the most
	// memory near the game's code is still free.
	SKSE::AllocTrampoline(512);
	const auto runtime = REL::Module::get().version();
	SKSE::log::info("Ready Player-2 {} loaded in Skyrim {}", SKSE::GetPluginVersion().string(), runtime.string());

	Travel::RegisterSaveData();
	SKSE::GetMessagingInterface()->RegisterListener([](SKSE::MessagingInterface::Message* message) {
		if (message->type == SKSE::MessagingInterface::kDataLoaded) {
			InstallFrameCap();
			BlockTest::Install();
			Travel::Install();
			PoseTest::Install();
			LauncherStart::Install();  // launcher L2b: load the picked save from the main menu; say "ready"
			Bridge::Start();
			AvatarLink::Start();
			AvatarRender::Install();
			SteveControls::Install();
			SteveCamera::Install();
			StevePuppet::Install();  // step 5e-4: Minecraft movement
			SteveCombat::Install();  // step 5e-2: Minecraft combat
			SteveSounds::Install();  // step 5e-3: the Dragonborn's own sounds muted while Steve is shown
			McBlockCollision::Install();  // step 5d-7a: Minecraft's terrain as collision objects (test, J)
			McMobs::Install();  // step 6d-2: his hits on the Minecraft mobs' stand-ins
			StandInTest::Install();  // TEMPORARY: why mob stand-ins crash when they move (key N)
			StrCompat::Install();  // prototype 3: Skyrim Together skips input while Skyrim is not in front
			DragonbornControls::Install();  // step 5d-7b2: Minecraft's window drives the Dragonborn on its terrain
			SKSE::log::info("Game data loaded; background mode switches on whenever Skyrim is not the front window");
			WatchFocus();
		} else if (message->type == SKSE::MessagingInterface::kPostLoadGame || message->type == SKSE::MessagingInterface::kNewGame) {
			LauncherStart::OnGameLoaded();
		}
	});
	return true;
}
