// Step 5d-7b2: the Dragonborn visiting Minecraft is played from Minecraft's window (docs/research/minecraft-terrain-in-skyrim.md).
// Step 6c-2: all of his keys, the mouse buttons and the wheel, also inside his Skyrim menus
// (docs/research/skyrim-interface-in-minecraft.md, DECIDED by the owner, November 20, 2026).
//
// Controls follow the character (DECIDED by the owner, November 15, 2026; master design principle 20): his keys are
// Skyrim's, with Skyrim's own key settings, so rebinding a key in Skyrim carries over. While Minecraft's window drives him,
// Minecraft hands Skyrim every key (except its chat and command keys while no Skyrim menu is open, kept for tests), its mouse
// buttons, wheel and mouse movement. They are played in here as if Skyrim's own keyboard and mouse had produced them (after
// each device's Poll, through Skyrim's input queue), each labelled with the action Skyrim's control map gives it in the
// current input context (gameplay, or the open menu's), so Skyrim's own handlers move him, open his menus (Tab, I, M, J, P,
// Esc...) and work them. His menus are drawn into Minecraft's window by SkyrimInterface.cpp; Skyrim's own pointer is part of
// that picture. While a Skyrim menu is open (kDragonMenu in the visit), Minecraft sends everything.
//
// Not yet: typed text (character events: naming, searching in SkyUI), and Minecraft's own pause menu while he visits
// (Esc is Skyrim's now; Minecraft's chat and commands remain for tests).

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
		std::atomic_bool gMenuOpen{ false };

		// The action Skyrim's control map gives this button now: the first input context, from the top of Skyrim's context stack
		// down, that maps it. The inventory's own context maps no mouse movement; the item menus' context below it maps it to
		// "Cursor" (controlmap.txt; owner's test of 0.73: asking only the top context, the pointer froze in the inventory).
		// Empty if no context maps it.
		RE::BSFixedString UserEvent(std::uint32_t a_id, RE::INPUT_DEVICE a_device)
		{
			auto* controls = RE::ControlMap::GetSingleton();
			if (!controls) return {};
			const auto& stack = controls->GetRuntimeData().contextPriorityStack;
			for (auto i = stack.size(); i > 0; --i) {
				const auto name = controls->GetUserEventName(a_id, a_device, stack[i - 1]);
				if (!name.empty()) return RE::BSFixedString(std::string(name).c_str());
			}
			const auto name = controls->GetUserEventName(a_id, a_device, RE::UserEvents::INPUT_CONTEXT_ID::kGameplay);
			return name.empty() ? RE::BSFixedString{} : RE::BSFixedString(std::string(name).c_str());
		}

		bool CheckMenuOpen()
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
		std::uint32_t        gPresses = 0, gClicks = 0, gWheel = 0, gMouseEvents = 0;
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
			// Minecraft stopped writing (frozen or closed). 1 s, not 250 ms (owner's test of 0.98: a short freeze in its window, while it
			// loaded his new look as he drew an arrow, let go of the held mouse button and the bow fired at once).
			if (want && now - lastChange > std::chrono::milliseconds(1000)) want = false;
			if (want != was) {
				was = want;
				SKSE::log::info("Dragonborn controls: {}", want ? "on, Minecraft's window drives Skyrim (keys, mouse, his menus)"
				                                               : "off, Skyrim's own keyboard and mouse again");
			}
			return want;
		}

		bool Bit(const std::uint32_t (&a_bits)[16], std::uint32_t a_sdl) { return a_sdl < 512 && ((a_bits[a_sdl >> 5] >> (a_sdl & 31)) & 1); }

		// One button's state as Skyrim's devices report it: a press (value 1, held 0), a held event every frame with the time
		// held (Skyrim's sneak, sprint and run read those times), then the release (value 0). The label is fixed at the press.
		struct Button
		{
			bool              down = false;
			float             held = 0.0f;
			RE::BSFixedString label;
		};

		// 6d-2 polish (owner, November 22, 2026): his Activate key (E) is also Minecraft's Use (right click: doors, chests, beds,
		// villagers). How many held buttons Skyrim maps to Activate now; McMobs sends the change from the main thread.
		std::atomic_int gActivateHeld{ 0 };

		bool IsActivate(const RE::BSFixedString& a_label)
		{
			auto* events = RE::UserEvents::GetSingleton();
			return events && !a_label.empty() && a_label == events->activate;
		}

		// TEMPORARY diagnosis (owner's test of 0.97: the bow fires at once instead of drawing while held): each mouse press and
		// release we give Skyrim, with the time held.
		void NoteMouse(RE::INPUT_DEVICE a_device, std::uint32_t a_id, bool a_down, float a_held, const RE::BSFixedString& a_label)
		{
			// TEMPORARY (1.0.4, owner's test under Skyrim Together: no sprint or crouch): each key press too, with Skyrim's action.
			if (a_device == RE::INPUT_DEVICE::kKeyboard && a_down) {
				SKSE::log::info("Dragonborn controls: key {:#04x} down ({})", a_id, a_label.empty() ? "no action" : a_label.c_str());
			}
			if (a_device != RE::INPUT_DEVICE::kMouse) return;
			SKSE::log::info("Dragonborn controls: mouse button {} {} ({}){}", a_id, a_down ? "down" : "up", a_label.empty() ? "no action" : a_label.c_str(),
				a_down ? std::string() : fmt::format(" after {:.2f} s", a_held));
		}

		void Play(RE::BSInputEventQueue* a_queue, RE::INPUT_DEVICE a_device, std::uint32_t a_id, Button& a_button, bool a_want, int a_pass, float a_delta, std::uint32_t& a_count)
		{
			if (a_pass == 0 && !a_want && a_button.down) {
				a_button.down = false;
				a_queue->AddButtonEvent(a_device, static_cast<std::int32_t>(a_id), 0.0f, std::max(a_button.held + a_delta, 0.001f), a_button.label);
				if (IsActivate(a_button.label)) --gActivateHeld;
				NoteMouse(a_device, a_id, false, a_button.held + a_delta, a_button.label);
			} else if (a_pass == 1 && a_want) {
				if (!a_button.down) {
					a_button.down = true;
					a_button.held = 0.0f;
					a_button.label = UserEvent(a_id, a_device);
					if (IsActivate(a_button.label)) ++gActivateHeld;
					NoteMouse(a_device, a_id, true, 0.0f, a_button.label);
					++a_count;
				} else {
					a_button.held += a_delta;
				}
				a_queue->AddButtonEvent(a_device, static_cast<std::int32_t>(a_id), 1.0f, a_button.held, a_button.label);
			}
		}

		// After Skyrim's keyboard has been read: Minecraft's keys, as Skyrim's keyboard reports them.
		std::array<Button, 256> gKeys{};  // the keys Minecraft holds down for Skyrim (KeyHeld)

		void InjectKeys(float a_delta)
		{
			auto& keys = gKeys;
			AvatarLink::DragonDrive d{};
			const bool driving = Driving(d);
			auto*      queue = RE::BSInputEventQueue::GetSingleton();
			if (!queue) return;
			// Releases first, so a full queue (10 button events a frame) never keeps a key stuck down.
			for (int pass = 0; pass < 2; ++pass) {
				for (std::uint32_t dik = 1; dik < 256; ++dik) {
					const auto sdl = KeyCodes::kDikToSdl[dik];
					const bool want = driving && sdl && Bit(d.keysHeld, sdl);
					Play(queue, RE::INPUT_DEVICE::kKeyboard, dik, keys[dik], want, pass, a_delta, gPresses);
				}
			}
		}

		// After Skyrim's mouse has been read: Minecraft's mouse movement since the last frame, its buttons and its wheel.
		void InjectMouse(float a_delta)
		{
			static bool                  have = false;
			static std::int64_t          lastX = 0, lastY = 0;
			static std::int32_t          lastWheel = 0;
			static std::array<Button, 8> buttons{};
			AvatarLink::DragonDrive d{};
			const bool driving = Driving(d);
			auto*      queue = RE::BSInputEventQueue::GetSingleton();
			if (!queue) return;
			for (int pass = 0; pass < 2; ++pass) {
				for (std::uint32_t b = 0; b < buttons.size(); ++b) {
					Play(queue, RE::INPUT_DEVICE::kMouse, b, buttons[b], driving && ((d.mouseButtons >> b) & 1), pass, a_delta, gClicks);
				}
			}
			if (!driving) {
				have = false;
				return;
			}
			if (!have) {
				have = true;
				lastX = d.mouseX;
				lastY = d.mouseY;
				lastWheel = d.wheel;
				return;
			}
			// The wheel: one press per notch (Skyrim's wheel "buttons"), at most two a frame; the rest wait for the next frames.
			for (int sent = 0; sent < 2 && d.wheel != lastWheel; ++sent) {
				const bool up = d.wheel > lastWheel;
				lastWheel += up ? 1 : -1;
				const auto id = up ? RE::BSWin32MouseDevice::Keys::kWheelUp : RE::BSWin32MouseDevice::Keys::kWheelDown;
				queue->AddButtonEvent(RE::INPUT_DEVICE::kMouse, static_cast<std::int32_t>(id), 1.0f, 0.0f, UserEvent(id, RE::INPUT_DEVICE::kMouse));
				++gWheel;
			}
			const auto dx = static_cast<std::int32_t>(std::clamp<std::int64_t>(d.mouseX - lastX, -10000, 10000));
			const auto dy = static_cast<std::int32_t>(std::clamp<std::int64_t>(d.mouseY - lastY, -10000, 10000));
			lastX = d.mouseX;
			lastY = d.mouseY;
			if (!dx && !dy) return;
			if (queue->mouseEventCount >= RE::BSInputEventQueue::MAX_MOUSE_EVENTS) {
				auto& m = queue->GetRuntimeData().mouseEvents[0];  // Skyrim's own mouse moved too this frame: add ours to it
				m.mouseInputX += dx;
				m.mouseInputY += dy;
			} else {
				constexpr std::uint32_t kMouseMove = 0xA;  // the mouse's movement in Skyrim's control map ("Look" in gameplay)
				auto label = UserEvent(kMouseMove, RE::INPUT_DEVICE::kMouse);
				if (label.empty()) {
					if (auto* ue = RE::UserEvents::GetSingleton()) label = ue->look;
				}
				queue->AddMouseMoveEvent(dx, dy, label);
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
			SKSE::log::info("Dragonborn controls, last 5 s: {} keyboard and {} mouse reads; from Minecraft {} key presses, {} clicks, {} wheel notches, "
			                "{} mouse moves ({} pixels); Skyrim menu open: {}; Skyrim's move input now ({:.2f}, {:.2f})",
				gKeyPolls.exchange(0), gMousePolls.exchange(0), std::exchange(gPresses, 0), std::exchange(gClicks, 0), std::exchange(gWheel, 0),
				std::exchange(gMouseEvents, 0), std::exchange(gMouseMoved, 0), gMenuOpen.load() ? "yes" : "no", move.x, move.y);
		}

		struct KeyboardPoll
		{
			static void thunk(RE::BSWin32KeyboardDevice* a_this, float a_delta)
			{
				// 1.0.5: while Minecraft drives, Skyrim's own reading of the real keyboard is skipped. Plain Skyrim reads nothing in
				// the background, but under Skyrim Together it does, so every key came twice (owner's test of 1.0.4: Tab's menu
				// closed at once, sneak switched off again, sprint stopped).
				// 1.0.9: and not only while Minecraft drives: with Minecraft's chat open (/ or T) it does not drive, and the typed keys
				// reached Skyrim too (owner: / opened his skills). In the background during a visit, Skyrim reads no real keys.
				if (!(gVisiting && !gFront)) func(a_this, a_delta);
				++gKeyPolls;
				gMenuOpen = CheckMenuOpen();
				InjectKeys(a_delta);
				Report();
			}
			static inline REL::Relocation<decltype(thunk)> func;
		};

		struct MousePoll
		{
			static void thunk(RE::BSWin32MouseDevice* a_this, float a_delta)
			{
				// 1.0.9: and not only while Minecraft drives: with Minecraft's chat open (/ or T) it does not drive, and the typed keys
				// reached Skyrim too (owner: / opened his skills). In the background during a visit, Skyrim reads no real keys.
				if (!(gVisiting && !gFront)) func(a_this, a_delta);  // 1.0.5: as for the keyboard
				++gMousePolls;
				InjectMouse(a_delta);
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
		SKSE::log::info("Dragonborn controls ready: on Minecraft's terrain, Minecraft's window drives him and his menus with Skyrim's own key settings");
	}

	void SetVisiting(bool a_visiting) { gVisiting = a_visiting; }
	bool Visiting() { return gVisiting; }
	bool MenuOpen() { return gMenuOpen; }
	bool KeyHeld(std::uint32_t a_dik) { return a_dik < 256 && gKeys[a_dik].down; }
	bool ActivateHeld() { return gActivateHeld.load() > 0; }

	void SetFront(bool a_front) { gFront = a_front; }

	void SkyrimKeys(std::uint32_t (&a_out)[16])
	{
		// Every key on the keyboard: Skyrim's control map decides what each does (Minecraft keeps its chat and command keys
		// while no Skyrim menu is open, DragonbornControls.java).
		std::fill(std::begin(a_out), std::end(a_out), 0u);
		for (std::uint32_t dik = 1; dik < 256; ++dik) {
			const auto sdl = KeyCodes::kDikToSdl[dik];
			if (sdl && sdl < 512) a_out[sdl >> 5] |= 1u << (sdl & 31);
		}
		// A warning if Skyrim stops reading its keyboard in the background (then nothing above would run).
		static auto          since = Clock::now();
		static std::uint32_t lastPolls = 0;
		static bool          warned = false;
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
