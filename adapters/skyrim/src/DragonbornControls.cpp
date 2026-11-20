// Step 5d-7b2: the Dragonborn visiting Minecraft is played from Minecraft's window (docs/research/minecraft-terrain-in-skyrim.md).
//
// Controls follow the character (DECIDED by the owner, November 15, 2026; master design principle 20): his keys are
// Skyrim's, read from Skyrim's own control map, so rebinding a key in Skyrim carries over. Skyrim tells Minecraft which keys
// its movement controls use (SkyrimKeys, in the visit record); while Minecraft's window is in front, Minecraft hands those
// keys and its mouse movement back instead of using them, and they are played in here as if Skyrim's own keyboard and mouse
// had produced them (after each device's Poll, through Skyrim's input queue). So Skyrim's own handlers move him, with
// Skyrim's mouse sensitivity, run, sprint and sneak rules, and its camera; Minecraft's camera follows Skyrim's.
//
// PROPOSED for this step (Claude Code): only the movement controls (Forward, Back, Strafe, Jump, Sneak, Sprint, Run, Toggle
// Always Run, Auto-Move, Toggle POV) and mouse look. Every other key and the mouse buttons stay Minecraft's for now (chat and
// commands for tests, Esc for its pause menu), because Skyrim's menus are not shown in Minecraft yet.

#include "DragonbornControls.h"

#include "AvatarLink.h"
#include "KeyCodes.h"

namespace DragonbornControls
{
	namespace
	{
		using Clock = std::chrono::steady_clock;

		std::atomic_bool gVisiting{ false };
		std::atomic_bool gFront{ true };

		// The Skyrim controls Minecraft's window may drive.
		constexpr int kControls = 11;
		const RE::BSFixedString* Control(int a_index)
		{
			auto* ue = RE::UserEvents::GetSingleton();
			if (!ue) return nullptr;
			switch (a_index) {
			case 0: return &ue->forward;
			case 1: return &ue->back;
			case 2: return &ue->strafeLeft;
			case 3: return &ue->strafeRight;
			case 4: return &ue->jump;
			case 5: return &ue->sneak;
			case 6: return &ue->sprint;
			case 7: return &ue->run;
			case 8: return &ue->toggleRun;
			case 9: return &ue->autoMove;
			case 10: return &ue->togglePOV;
			default: return nullptr;
			}
		}

		// DirectInput key -> the control it stands for (-1: none), from Skyrim's control map (gameplay).
		std::array<std::int8_t, 256> Mapping()
		{
			std::array<std::int8_t, 256> map;
			map.fill(-1);
			auto* controls = RE::ControlMap::GetSingleton();
			if (!controls) return map;
			for (int i = 0; i < kControls; ++i) {
				const auto* name = Control(i);
				if (!name || name->empty()) continue;
				const auto key = controls->GetMappedKey(name->c_str(), RE::INPUT_DEVICE::kKeyboard);
				if (key < 256 && key != RE::ControlMap::kInvalid && map[key] < 0) map[key] = static_cast<std::int8_t>(i);
			}
			return map;
		}

		bool BlockingMenuOpen()
		{
			auto* ui = RE::UI::GetSingleton();
			if (!ui) return false;
			for (const auto& menu : ui->menuStack) {
				if (menu && menu->menuFlags.any(RE::UI_MENU_FLAGS::kPausesGame, RE::UI_MENU_FLAGS::kUsesCursor)) return true;
			}
			return false;
		}

		// Counters for the log (every 5 s while driving).
		std::atomic_uint32_t gKeyPolls{ 0 }, gMousePolls{ 0 };
		std::uint32_t        gPresses = 0, gMouseEvents = 0;
		std::int64_t         gMouseMoved = 0;

		// Whether Minecraft's input is ours this frame (and what it is).
		bool Driving(AvatarLink::DragonDrive& a_drive)
		{
			static std::uint32_t     lastFrame = 0;
			static Clock::time_point lastChange{};
			static bool              was = false;
			bool want = gVisiting && !gFront && AvatarLink::MinecraftAlive() && AvatarLink::ReadDragonDrive(a_drive) && a_drive.driving;
			const auto now = Clock::now();
			if (want && a_drive.frame != lastFrame) {
				lastFrame = a_drive.frame;
				lastChange = now;
			}
			if (want && now - lastChange > std::chrono::milliseconds(250)) want = false;  // Minecraft stopped writing (frozen or closed)
			const bool menu = want && BlockingMenuOpen();
			if (menu) want = false;
			if (want != was) {
				was = want;
				SKSE::log::info("Dragonborn controls: {}", want ? "on, Minecraft's window drives Skyrim's movement and look"
				                                               : (menu ? "off, a Skyrim menu is open" : "off, Skyrim's own keyboard and mouse again"));
			}
			return want;
		}

		bool Bit(const std::uint32_t (&a_bits)[16], std::uint32_t a_sdl) { return a_sdl < 512 && ((a_bits[a_sdl >> 5] >> (a_sdl & 31)) & 1); }

		// After Skyrim's keyboard has been read: Minecraft's keys, as Skyrim's keyboard reports them (a press, then a held event
		// every frame with the time held, then the release; Skyrim's sneak, sprint and run read those times).
		void InjectKeys(float a_delta)
		{
			static std::array<bool, 256>   down{};
			static std::array<float, 256>  held{};
			static std::array<std::int8_t, 256> control{};
			AvatarLink::DragonDrive d{};
			const bool driving = Driving(d);
			auto*      queue = RE::BSInputEventQueue::GetSingleton();
			if (!queue) return;
			const auto map = driving ? Mapping() : std::array<std::int8_t, 256>{};
			// Releases first, so a full queue (10 button events a frame) never keeps a key stuck down.
			for (int pass = 0; pass < 2; ++pass) {
				for (std::uint32_t dik = 1; dik < 256; ++dik) {
					const auto sdl = KeyCodes::kDikToSdl[dik];
					const bool want = driving && sdl && map[dik] >= 0 && Bit(d.keysHeld, sdl);
					if (pass == 0 && !want && down[dik]) {
						down[dik] = false;
						const auto* name = Control(control[dik]);
						queue->AddButtonEvent(RE::INPUT_DEVICE::kKeyboard, static_cast<std::int32_t>(dik), 0.0f, std::max(held[dik] + a_delta, 0.001f),
							name ? *name : RE::BSFixedString{});
					} else if (pass == 1 && want) {
						const auto* name = Control(map[dik]);
						if (!down[dik]) {
							down[dik] = true;
							held[dik] = 0.0f;
							control[dik] = map[dik];
							++gPresses;
						} else {
							held[dik] += a_delta;
						}
						queue->AddButtonEvent(RE::INPUT_DEVICE::kKeyboard, static_cast<std::int32_t>(dik), 1.0f, held[dik], name ? *name : RE::BSFixedString{});
					}
				}
			}
		}

		// After Skyrim's mouse has been read: Minecraft's mouse movement since the last frame.
		void InjectMouse()
		{
			static bool         have = false;
			static std::int64_t lastX = 0, lastY = 0;
			AvatarLink::DragonDrive d{};
			if (!Driving(d)) {
				have = false;
				return;
			}
			if (!have) {
				have = true;
				lastX = d.mouseX;
				lastY = d.mouseY;
				return;
			}
			const auto dx = static_cast<std::int32_t>(std::clamp<std::int64_t>(d.mouseX - lastX, -10000, 10000));
			const auto dy = static_cast<std::int32_t>(std::clamp<std::int64_t>(d.mouseY - lastY, -10000, 10000));
			lastX = d.mouseX;
			lastY = d.mouseY;
			if (!dx && !dy) return;
			auto* queue = RE::BSInputEventQueue::GetSingleton();
			auto* ue = RE::UserEvents::GetSingleton();
			if (!queue || !ue) return;
			if (queue->mouseEventCount >= RE::BSInputEventQueue::MAX_MOUSE_EVENTS) {
				auto& m = queue->GetRuntimeData().mouseEvents[0];  // Skyrim's own mouse moved too this frame: add ours to it
				m.mouseInputX += dx;
				m.mouseInputY += dy;
			} else {
				queue->AddMouseMoveEvent(dx, dy, ue->look);
			}
			++gMouseEvents;
			gMouseMoved += std::abs(dx) + std::abs(dy);
		}

		void Report()
		{
			static auto next = Clock::now();
			if (Clock::now() < next) return;
			next = Clock::now() + std::chrono::seconds(5);
			AvatarLink::DragonDrive d{};
			if (!Driving(d)) return;
			auto*      controls = RE::PlayerControls::GetSingleton();
			const auto move = controls ? controls->data.moveInputVec : RE::NiPoint2{};
			SKSE::log::info("Dragonborn controls, last 5 s: {} keyboard and {} mouse reads, {} key presses and {} mouse moves ({} pixels) from Minecraft; "
			                "Skyrim's move input now ({:.2f}, {:.2f})",
				gKeyPolls.exchange(0), gMousePolls.exchange(0), std::exchange(gPresses, 0), std::exchange(gMouseEvents, 0), std::exchange(gMouseMoved, 0), move.x, move.y);
		}

		struct KeyboardPoll
		{
			static void thunk(RE::BSWin32KeyboardDevice* a_this, float a_delta)
			{
				func(a_this, a_delta);
				++gKeyPolls;
				InjectKeys(a_delta);
				Report();
			}
			static inline REL::Relocation<decltype(thunk)> func;
		};

		struct MousePoll
		{
			static void thunk(RE::BSWin32MouseDevice* a_this, float a_delta)
			{
				func(a_this, a_delta);
				++gMousePolls;
				InjectMouse();
			}
			static inline REL::Relocation<decltype(thunk)> func;
		};
	}

	void Install()
	{
		REL::Relocation<std::uintptr_t> keyboardVtbl{ RE::VTABLE_BSWin32KeyboardDevice[0] };
		KeyboardPoll::func = keyboardVtbl.write_vfunc(0x2, KeyboardPoll::thunk);
		REL::Relocation<std::uintptr_t> mouseVtbl{ RE::VTABLE_BSWin32MouseDevice[0] };
		MousePoll::func = mouseVtbl.write_vfunc(0x2, MousePoll::thunk);
		SKSE::log::info("Dragonborn controls ready: on Minecraft's terrain, Minecraft's window drives his movement and look with Skyrim's own key settings");
	}

	void SetVisiting(bool a_visiting) { gVisiting = a_visiting; }
	bool Visiting() { return gVisiting; }

	void SetFront(bool a_front) { gFront = a_front; }

	void SkyrimKeys(std::uint32_t (&a_out)[16])
	{
		std::fill(std::begin(a_out), std::end(a_out), 0u);
		const auto map = Mapping();
		for (std::uint32_t dik = 1; dik < 256; ++dik) {
			const auto sdl = KeyCodes::kDikToSdl[dik];
			if (map[dik] >= 0 && sdl && sdl < 512) a_out[sdl >> 5] |= 1u << (sdl & 31);
		}
		// A warning if Skyrim stops reading its keyboard in the background (then nothing above would run).
		static auto        since = Clock::now();
		static std::uint32_t lastPolls = 0;
		static bool        warned = false;
		AvatarLink::DragonDrive d{};
		const bool wanted = gVisiting && !gFront && AvatarLink::ReadDragonDrive(d) && d.driving;
		const auto polls = gKeyPolls.load();
		if (!wanted || polls != lastPolls) {
			lastPolls = polls;
			since = Clock::now();
		} else if (!warned && Clock::now() - since > std::chrono::seconds(2)) {
			warned = true;
			SKSE::log::warn("Dragonborn controls: Minecraft is driving, but Skyrim has not read its keyboard for 2 s (in the background?); its keys cannot arrive");
		}
	}
}
