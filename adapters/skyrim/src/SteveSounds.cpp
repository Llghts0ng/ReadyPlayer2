// Step 5e-3, sounds (owner, November 15, 2026): while Steve is shown in Skyrim, the Dragonborn's own sounds are muted;
// Steve's own sounds come from Minecraft itself (adapters/minecraft/.../mixin/SoundManagerMixin.java), and Skyrim's world
// sounds stay on.
//
// Skyrim attaches a body's sounds (footsteps, grunts and pain voice, armour, splashes) to that body's nodes with
// BSSoundHandle::SetObjectToFollow, so they move with it. That function is intercepted (Microsoft Detours): a sound set
// to follow any node of the player's first- or third-person body is turned down to silence while Steve is shown. Sounds
// placed in the world (a blade hitting him, a door, the weather) are left alone. UNVERIFIED: that every one of the body's
// own sounds is attached this way (the log counts how many were muted).

#include "SteveSounds.h"

#include <detours/detours.h>

#include "AvatarRender.h"

namespace SteveSounds
{
	namespace
	{
		using SetObjectToFollowFn = void (*)(RE::BSSoundHandle*, RE::NiAVObject*);
		SetObjectToFollowFn          gSetObjectToFollow = nullptr;
		std::atomic_bool             gMute{ false };
		std::atomic<std::uint32_t>   gMuted{ 0 };

		bool OnPlayerBody(const RE::NiAVObject* a_node)
		{
			auto* player = RE::PlayerCharacter::GetSingleton();
			if (!player) return false;
			const RE::NiAVObject* third = player->Get3D(false);
			const RE::NiAVObject* first = player->Get3D(true);
			int depth = 0;
			for (auto* n = a_node; n && depth < 64; n = n->parent, ++depth) {
				if (n == third || n == first) return true;
			}
			return false;
		}

		void HookedSetObjectToFollow(RE::BSSoundHandle* a_handle, RE::NiAVObject* a_node)
		{
			gSetObjectToFollow(a_handle, a_node);
			if (gMute && a_handle && a_node && OnPlayerBody(a_node)) {
				a_handle->SetVolume(0.0f);
				++gMuted;
			}
		}
	}

	void Install()
	{
		gSetObjectToFollow = reinterpret_cast<SetObjectToFollowFn>(REL::RelocationID(66375, 67636).address());
		DetourTransactionBegin();
		DetourUpdateThread(::GetCurrentThread());
		DetourAttach(reinterpret_cast<PVOID*>(&gSetObjectToFollow), reinterpret_cast<PVOID>(&HookedSetObjectToFollow));
		const LONG result = DetourTransactionCommit();
		SKSE::log::info("Steve sounds: intercepted BSSoundHandle::SetObjectToFollow: {}", result == NO_ERROR ? "ok" : "FAILED");
	}

	void Update()
	{
		const bool mute = AvatarRender::SteveShown();
		if (mute != gMute.load()) {
			SKSE::log::info("Steve sounds: the Dragonborn's own sounds {}", mute ? "muted (Steve's come from Minecraft)" : "back on");
			gMute = mute;
		}
		static auto next = std::chrono::steady_clock::now();
		if (const auto now = std::chrono::steady_clock::now(); now >= next) {
			next = now + std::chrono::seconds(10);
			if (const auto n = gMuted.exchange(0)) SKSE::log::info("Steve sounds: {} sounds of the Dragonborn's body muted in 10 s", n);
		}
	}
}
