// Prototype 3, test 1 (plugin 1.0.3): living alongside Skyrim Together Reborn.
//
// Skyrim Together skips Skyrim's whole input reading (BSInputDeviceManager::PollInputDevices) whenever Skyrim's window is
// not the front window (its BSInputDeviceManager.cpp asks GetForegroundWindow). During a Dragonborn visit Minecraft is in
// front and hands its keys to Skyrim through Skyrim's own keyboard and mouse devices (DragonbornControls), so nothing
// arrived (owner's test, November 23, 2026). While he visits, GetForegroundWindow answers "Skyrim's window" to callers inside
// Skyrim Together's own code only; every other caller (Skyrim, our plugin, other mods) gets the real answer.
#include "StrCompat.h"

#include <detours/detours.h>
#include <intrin.h>

#include "DragonbornControls.h"

namespace StrCompat
{
	namespace
	{
		using ForegroundFn = HWND(WINAPI*)();
		ForegroundFn gRealForeground = &::GetForegroundWindow;
		HMODULE      gStrModule = nullptr;
		HWND         gSkyrimWindow = nullptr;
		std::atomic_uint64_t gAnswered{ 0 };

		bool FromStr(void* a_returnAddress)
		{
			HMODULE caller = nullptr;
			::GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
				static_cast<LPCWSTR>(a_returnAddress), &caller);
			return caller == gStrModule;
		}

		HWND WINAPI HookedForeground()
		{
			const HWND real = gRealForeground();
			if (gSkyrimWindow && real != gSkyrimWindow && DragonbornControls::Visiting() && FromStr(_ReturnAddress())) {
				if (gAnswered.fetch_add(1) == 0) {
					SKSE::log::info("Skyrim Together: told Skyrim's window is in front while he visits, so it reads the keys Minecraft hands over");
				}
				return gSkyrimWindow;
			}
			return real;
		}
	}

	bool Running() { return gStrModule != nullptr; }

	HWND RealForeground() { return gRealForeground(); }

	void Install()
	{
		gStrModule = ::GetModuleHandleW(L"SkyrimTogether.exe");
		if (!gStrModule) return;
		auto* renderer = RE::BSGraphics::Renderer::GetRendererDataSingleton();
		gSkyrimWindow = renderer ? reinterpret_cast<HWND>(renderer->renderWindows[0].hWnd) : nullptr;
		DetourTransactionBegin();
		DetourUpdateThread(::GetCurrentThread());
		DetourAttach(reinterpret_cast<PVOID*>(&gRealForeground), reinterpret_cast<PVOID>(&HookedForeground));
		const LONG result = DetourTransactionCommit();
		SKSE::log::info("Skyrim Together is running (its code at {:X}); its front-window check answered for visits: {}",
			reinterpret_cast<std::uintptr_t>(gStrModule), result == NO_ERROR && gSkyrimWindow ? "ok" : "FAILED");
	}
}
