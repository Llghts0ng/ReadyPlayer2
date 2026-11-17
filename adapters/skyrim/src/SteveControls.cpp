// Step 5e-1, being Steve in Skyrim: input to Minecraft while Steve is shown, and Skyrim's HUD giving way to
// Minecraft's (drawn by Overlay.cpp). Adapted from SkyCraft's Input.cpp and Game.cpp (HUD hiding)
// (https://github.com/chasmlol/SkyCraft), Copyright (c) 2026 chasmlol, MIT License; see third_party/skycraft.md.
// Changes for Ready Player-2 are GPL-3.0-or-later.
//
// Controls follow the character (DECIDED by the owner, November 15, 2026; master design principle 20): while Steve is
// shown, every key does what it does in Minecraft, read from Minecraft's own key settings. Every key Minecraft binds
// is Minecraft's (Esc pause menu, E inventory, Q drop, T chat, 1-9, F1, F3, ...). Until Minecraft's movement and
// combat arrive (5e-4, 5e-2), Skyrim still moves him: Minecraft's movement keys reach Skyrim labelled as Skyrim's
// Forward, Back, Strafe, Jump, Sneak, Sprint and Toggle POV controls (PassToSkyrim), the left mouse button attacks,
// and the right button reaches Skyrim as its Activate control (doors, people, containers, grabbing objects), as Minecraft's "use" does. Every other Skyrim keyboard
// control is off meanwhile (its menus, favourites, shouts); Skyrim's own control settings are never changed.
// The console (~) and our test keys stay unless Minecraft binds them. While a Minecraft screen is open (inventory,
// chat, pause menu), every key and the mouse are Minecraft's. A key belongs to whoever got it when it went down, so
// its release always reaches the same game (nothing stays stuck held).

#include "SteveControls.h"

#include "AvatarLink.h"
#include "AvatarRender.h"
#include "StevePuppet.h"

namespace SteveControls
{
	namespace
	{
		// DirectInput scan code (what Skyrim reports) -> SDL scancode (USB HID usage, what Minecraft uses). SkyCraft's table.
		constexpr auto kDikToSdl = [] {
			std::array<std::uint16_t, 256> t{};
			t[0x01] = 41;                                                                   // Esc
			for (int i = 0; i < 9; ++i) t[0x02 + i] = static_cast<std::uint16_t>(30 + i);  // 1-9
			t[0x0B] = 39;                                                                   // 0
			t[0x0C] = 45, t[0x0D] = 46, t[0x0E] = 42, t[0x0F] = 43;                         // - = Backspace Tab
			t[0x10] = 20, t[0x11] = 26, t[0x12] = 8, t[0x13] = 21, t[0x14] = 23;            // Q W E R T
			t[0x15] = 28, t[0x16] = 24, t[0x17] = 12, t[0x18] = 18, t[0x19] = 19;           // Y U I O P
			t[0x1A] = 47, t[0x1B] = 48, t[0x1C] = 40, t[0x1D] = 224;                        // [ ] Enter LCtrl
			t[0x1E] = 4, t[0x1F] = 22, t[0x20] = 7, t[0x21] = 9, t[0x22] = 10;              // A S D F G
			t[0x23] = 11, t[0x24] = 13, t[0x25] = 14, t[0x26] = 15;                         // H J K L
			t[0x27] = 51, t[0x28] = 52, t[0x29] = 53, t[0x2A] = 225, t[0x2B] = 49;          // ; ' ` LShift backslash
			t[0x2C] = 29, t[0x2D] = 27, t[0x2E] = 6, t[0x2F] = 25, t[0x30] = 5;             // Z X C V B
			t[0x31] = 17, t[0x32] = 16, t[0x33] = 54, t[0x34] = 55, t[0x35] = 56;           // N M , . /
			t[0x36] = 229, t[0x37] = 85, t[0x38] = 226, t[0x39] = 44, t[0x3A] = 57;         // RShift KP* LAlt Space Caps
			for (int i = 0; i < 10; ++i) t[0x3B + i] = static_cast<std::uint16_t>(58 + i);  // F1-F10
			t[0x45] = 83, t[0x46] = 71;                                                     // NumLock ScrollLock
			t[0x47] = 95, t[0x48] = 96, t[0x49] = 97, t[0x4A] = 86;                         // KP7 KP8 KP9 KP-
			t[0x4B] = 92, t[0x4C] = 93, t[0x4D] = 94, t[0x4E] = 87;                         // KP4 KP5 KP6 KP+
			t[0x4F] = 89, t[0x50] = 90, t[0x51] = 91, t[0x52] = 98, t[0x53] = 99;           // KP1 KP2 KP3 KP0 KP.
			t[0x56] = 100, t[0x57] = 68, t[0x58] = 69;                                      // OEM102 F11 F12
			t[0x9C] = 88, t[0x9D] = 228, t[0xB5] = 84, t[0xB7] = 70, t[0xB8] = 230;         // KPEnter RCtrl KP/ PrtSc RAlt
			t[0xC5] = 72, t[0xC7] = 74, t[0xC8] = 82, t[0xC9] = 75, t[0xCB] = 80;           // Pause Home Up PgUp Left
			t[0xCD] = 79, t[0xCF] = 77, t[0xD0] = 81, t[0xD1] = 78, t[0xD2] = 73;           // Right End Down PgDn Insert
			t[0xD3] = 76, t[0xDB] = 227, t[0xDC] = 231, t[0xDD] = 101;                      // Delete LWin RWin Menu
			return t;
		}();

		// SDL scancode -> DirectInput scan code: Minecraft's keys as Skyrim's control map names them.
		constexpr auto kSdlToDik = [] {
			std::array<std::uint16_t, 512> t{};
			for (std::uint16_t dik = 0; dik < 256; ++dik) {
				if (kDikToSdl[dik] && !t[kDikToSdl[dik]]) t[kDikToSdl[dik]] = dik;
			}
			return t;
		}();

		// Minecraft's movement keys (and its view key): Skyrim still moves Steve with them until step 5e-4.
		bool IsMovementKey(std::uint32_t a_sdl)
		{
			if (!a_sdl) return false;
			for (int i = AvatarLink::kBindForward; i <= AvatarLink::kBindPerspective; ++i) {
				if (AvatarLink::McBinding(static_cast<AvatarLink::McBind>(i)) == a_sdl) return true;
			}
			return false;
		}

		enum class Owner : std::uint8_t { kSkyrim, kMinecraft };
		std::array<Owner, 256> gKeyOwner{};
		std::array<Owner, 16>  gMouseOwner{};

		// Snapshots taken once a frame (Frame()), so every handler of one input batch decides the same way.
		bool gSteveMode = false;  // Steve shown, Skyrim in front, Minecraft driven by Skyrim: HUD swapped
		bool gActive = false;     // ... and no Skyrim menu open: input routed
		bool gScreenOpen = false; // a Minecraft screen is open
		bool gMinecraftMoves = false;  // step 5e-4: Minecraft's movement moves Steve, so its movement keys are its own
		std::atomic_bool gFront{ true };
		int  gCursorX = 0, gCursorY = 0;
		int  gViewW = 1920, gViewH = 1080;

		bool AnyBlockingMenuOpen()
		{
			auto* ui = RE::UI::GetSingleton();
			if (!ui) return false;
			for (const auto& menu : ui->menuStack) {
				if (menu && menu->menuFlags.any(RE::UI_MENU_FLAGS::kPausesGame, RE::UI_MENU_FLAGS::kUsesCursor)) return true;
			}
			return false;
		}

		bool IsWheel(std::uint32_t a_mouseCode) { return a_mouseCode == 8 || a_mouseCode == 9; }

		// TEMPORARY test keys (docs/test-keys.md): always Skyrim's while no Minecraft screen is open. Minecraft 26.3 lists
		// its F3 debug shortcuts as key bindings (F3+N, F3+H, F3+L...), so without this, N, H and L went to Minecraft
		// while Steve was shown (owner's test, November 16, 2026: the second N press did nothing).
		bool IsTestKey(std::uint32_t a_dik)
		{
			switch (a_dik) {
			case 0x15:  // Y: show Steve
			case 0x31:  // N: shared method
			case 0x24:  // J: block physics test
			case 0x25:  // K: place a block
			case 0x26:  // L: remove a block
			case 0x23:  // H: safe home
			case 0x18:  // O: trip to Minecraft
			case 0x16:  // U: pose test
				return true;
			default:
				return false;
			}
		}

		// Who this event belongs to. Decided when a key goes down and remembered, so its held and release events follow.
		Owner OwnerOf(const RE::InputEvent* a_event)
		{
			if (!gActive) return Owner::kSkyrim;
			switch (a_event->GetEventType()) {
			case RE::INPUT_EVENT_TYPE::kMouseMove:
				return gScreenOpen ? Owner::kMinecraft : Owner::kSkyrim;
			case RE::INPUT_EVENT_TYPE::kChar:
				return gScreenOpen ? Owner::kMinecraft : Owner::kSkyrim;
			case RE::INPUT_EVENT_TYPE::kButton:
				break;
			default:
				return Owner::kSkyrim;  // gamepad sticks and the rest
			}
			auto*      button = static_cast<const RE::ButtonEvent*>(a_event);
			const auto code = button->GetIDCode();
			if (button->GetDevice() == RE::INPUT_DEVICE::kKeyboard) {
				auto& slot = gKeyOwner[code & 0xFF];
				if (button->IsDown()) {
					const std::uint32_t sdl = kDikToSdl[code & 0xFF];
					if (gScreenOpen) slot = Owner::kMinecraft;
					else if (IsTestKey(code)) slot = Owner::kSkyrim;  // our test keys stay Skyrim's (see IsTestKey)
					else if (IsMovementKey(sdl) && !(gMinecraftMoves && sdl != AvatarLink::McBinding(AvatarLink::kBindPerspective)))
						slot = Owner::kSkyrim;  // through Skyrim's controls, moved onto these keys (only the view key once Minecraft moves him)
					else slot = AvatarLink::McBinds(sdl) ? Owner::kMinecraft : Owner::kSkyrim;  // Skyrim's own are off
				}
				return slot;
			}
			if (button->GetDevice() == RE::INPUT_DEVICE::kMouse) {
				if (IsWheel(code)) return Owner::kMinecraft;  // the hotbar, as in Minecraft
				auto& slot = gMouseOwner[code & 0x0F];
				if (button->IsDown()) {
					if (gScreenOpen) slot = Owner::kMinecraft;
					else if (code == 0) slot = gMinecraftMoves ? Owner::kMinecraft : Owner::kSkyrim;  // left: attack (Minecraft's own once it moves him, 5e-2)
					else if (code == 1) slot = Owner::kSkyrim;  // right: Minecraft's "use", as Skyrim's Activate (PassToSkyrim)
					else slot = Owner::kMinecraft;              // middle (pick block) and the side buttons
				}
				return slot;
			}
			return Owner::kSkyrim;
		}

		// Sends Minecraft its share of an input batch.
		class InputSink final : public RE::BSTEventSink<RE::InputEvent*>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_event, RE::BSTEventSource<RE::InputEvent*>*) override
			{
				if (!a_event || !gActive) return RE::BSEventNotifyControl::kContinue;
				using AvatarLink::InputType;
				for (auto* e = *a_event; e; e = e->next) {
					if (OwnerOf(e) != Owner::kMinecraft) continue;
					switch (e->GetEventType()) {
					case RE::INPUT_EVENT_TYPE::kMouseMove:
						{
							auto* mm = e->AsMouseMoveEvent();
							gCursorX = std::clamp(gCursorX + mm->mouseInputX, 0, gViewW - 1);
							gCursorY = std::clamp(gCursorY + mm->mouseInputY, 0, gViewH - 1);
							AvatarLink::PushInput(InputType::kCursor, 0, gCursorX, gCursorY);
							break;
						}
					case RE::INPUT_EVENT_TYPE::kButton:
						{
							auto*      button = e->AsButtonEvent();
							const bool down = button->IsDown(), up = button->IsUp();
							if (!down && !up) break;  // held: Minecraft keeps its own key state
							const auto code = button->GetIDCode();
							if (button->GetDevice() == RE::INPUT_DEVICE::kKeyboard) {
								if (const auto sdl = kDikToSdl[code & 0xFF]) AvatarLink::PushInput(InputType::kKey, sdl, down ? 1 : 0);
							} else if (button->GetDevice() == RE::INPUT_DEVICE::kMouse) {
								if (IsWheel(code)) {
									if (down) AvatarLink::PushInput(InputType::kScroll, 0, code == 8 ? 120 : -120);
									break;
								}
								static constexpr std::uint16_t kSdlButton[8] = { 1, 3, 2, 4, 5, 0, 0, 0 };  // left, right, middle, 4, 5
								if (code < 8 && kSdlButton[code]) AvatarLink::PushInput(InputType::kMouseButton, kSdlButton[code], down ? 1 : 0);
							}
							break;
						}
					case RE::INPUT_EVENT_TYPE::kChar:
						AvatarLink::PushInput(InputType::kText, 0, static_cast<std::int32_t>(e->AsCharEvent()->keyCode));
						break;
					default:
						break;
					}
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};

		// The Skyrim control a Minecraft movement key stands for (nullptr: none).
		const RE::BSFixedString* SkyrimControlFor(std::uint32_t a_sdl)
		{
			auto* ue = RE::UserEvents::GetSingleton();
			if (!ue || !a_sdl) return nullptr;
			using AvatarLink::McBinding;
			if (McBinding(AvatarLink::kBindForward) == a_sdl) return &ue->forward;
			if (McBinding(AvatarLink::kBindBack) == a_sdl) return &ue->back;
			if (McBinding(AvatarLink::kBindLeft) == a_sdl) return &ue->strafeLeft;
			if (McBinding(AvatarLink::kBindRight) == a_sdl) return &ue->strafeRight;
			if (McBinding(AvatarLink::kBindJump) == a_sdl) return &ue->jump;
			if (McBinding(AvatarLink::kBindSneak) == a_sdl) return &ue->sneak;
			if (McBinding(AvatarLink::kBindSprint) == a_sdl) return &ue->sprint;
			if (McBinding(AvatarLink::kBindPerspective) == a_sdl) return &ue->togglePOV;
			return nullptr;
		}

		// Whether Skyrim's own controls see this event while Steve is shown, and as which Skyrim control. Skyrim's
		// controls see only Minecraft's movement keys, each labelled directly with the Skyrim control it stands for
		// (owner's test: changing Skyrim's control map moved only Forward, so the map is left alone), the left mouse
		// button (attack), mouse look and the console key. Sneak follows Minecraft's own setting: Skyrim's sneak
		// toggles on each press, so with Minecraft's "Sneak: Hold" the release is passed on as a second press.
		bool PassToSkyrim(RE::InputEvent* a_event)
		{
			if (OwnerOf(a_event) != Owner::kSkyrim) return false;
			auto* button = a_event->AsButtonEvent();
			// Right click reaches Skyrim as its own Activate control, so Skyrim's activation works in full: a press opens
			// doors, talks, picks up; holding grabs and carries objects; letting go drops them (owner's test 5: the
			// earlier one-shot activation could not grab). Skyrim no longer blocks with the right button meanwhile.
			if (button && button->GetDevice() == RE::INPUT_DEVICE::kMouse && button->GetIDCode() == 1) {
				if (auto* ue = RE::UserEvents::GetSingleton()) button->SetUserEvent(ue->activate);
				return true;
			}
			if (!button || button->GetDevice() != RE::INPUT_DEVICE::kKeyboard) return true;
			const auto code = button->GetIDCode();
			if (code == 0x29) return true;  // ~ console (developer tool)
			const auto* control = SkyrimControlFor(kDikToSdl[code & 0xFF]);
			if (!control) return false;  // Skyrim's own keyboard controls are off while Steve is shown
			button->SetUserEvent(*control);
			auto* ue = RE::UserEvents::GetSingleton();
			const bool holdSneak = (AvatarLink::McOptions() & AvatarLink::kOptToggleSneak) == 0;
			if (control == &ue->sneak && holdSneak && button->IsUp()) {
				auto* player = RE::PlayerCharacter::GetSingleton();
				if (player && player->IsSneaking()) {
					button->GetRuntimeData().value = 1.0f;  // released: a second press stands Steve up again
					button->GetRuntimeData().heldDownSecs = 0.0f;
				}
			}
			return true;
		}

		// Passes Skyrim's own handler only the events that are Skyrim's (SkyCraft's re-linking of the event chain).
		template <class Fn>
		RE::BSEventNotifyControl OnlySkyrims(RE::InputEvent* const* a_event, Fn&& a_call)
		{
			if (!a_event || !*a_event || !gActive) return a_call(a_event);
			std::vector<RE::InputEvent*> all, keep;
			for (auto* e = *a_event; e; e = e->next) {
				all.push_back(e);
				if (PassToSkyrim(e)) keep.push_back(e);
			}
			if (keep.size() == all.size()) return a_call(a_event);
			if (keep.empty()) return RE::BSEventNotifyControl::kContinue;
			std::vector<RE::InputEvent*> savedNext;
			savedNext.reserve(all.size());
			for (auto* e : all) savedNext.push_back(e->next);
			for (std::size_t i = 0; i < keep.size(); ++i) keep[i]->next = i + 1 < keep.size() ? keep[i + 1] : nullptr;
			RE::InputEvent* head = keep.front();
			const auto      result = a_call(&head);
			for (std::size_t i = 0; i < all.size(); ++i) all[i]->next = savedNext[i];
			return result;
		}

		// MenuControls opens Skyrim's menus (Tab, I, J, M, favourites on 1-8, quicksave, ...).
		struct MenuControlsHook
		{
			static RE::BSEventNotifyControl thunk(RE::MenuControls* a_this, RE::InputEvent* const* a_event, RE::BSTEventSource<RE::InputEvent*>* a_source)
			{
				return OnlySkyrims(a_event, [&](RE::InputEvent* const* a_events) { return func(a_this, a_events, a_source); });
			}
			static inline REL::Relocation<decltype(thunk)> func;
		};

		// PlayerControls turns input into the Skyrim player's actions: moving, looking, attacking, activating, the camera.
		struct PlayerControlsHook
		{
			static RE::BSEventNotifyControl thunk(RE::PlayerControls* a_this, RE::InputEvent* const* a_event, RE::BSTEventSource<RE::InputEvent*>* a_source)
			{
				return OnlySkyrims(a_event, [&](RE::InputEvent* const* a_events) { return func(a_this, a_events, a_source); });
			}
			static inline REL::Relocation<decltype(thunk)> func;
		};

		// Skyrim's health, magicka and stamina bars, charge meters and arrow count give way to Minecraft's HUD; the
		// compass, activation prompt, enemy health and messages stay (SkyCraft's choice; PROPOSED).
		void HideHud(bool a_hide)
		{
			auto* ui = RE::UI::GetSingleton();
			auto  hud = ui ? ui->GetMenu(RE::HUDMenu::MENU_NAME) : nullptr;
			if (!hud || !hud->uiMovie) return;
			static constexpr const char* kElements[] = {
				"_root.HUDMovieBaseInstance.Health",
				"_root.HUDMovieBaseInstance.Magica",
				"_root.HUDMovieBaseInstance.Stamina",
				"_root.HUDMovieBaseInstance.LeftChargeMeter",
				"_root.HUDMovieBaseInstance.RightChargeMeter",
				"_root.HUDMovieBaseInstance.ArrowInfoInstance",
			};
			const RE::GFxValue visible(!a_hide);
			for (const auto* path : kElements) hud->uiMovie->SetVariable((std::string(path) + "._visible").c_str(), visible);
		}

		// Skyrim's crosshair, hidden every frame and see-through too: Skyrim shows it again whenever it updates it.
		// Minecraft's own crosshair is drawn instead. The stealth eye still shows while sneaking.
		void HideCrosshair(bool a_hide, bool a_sneaking)
		{
			static bool hidden = false;
			if (!a_hide && !hidden) return;
			auto* ui = RE::UI::GetSingleton();
			auto  hud = ui ? ui->GetMenu(RE::HUDMenu::MENU_NAME) : nullptr;
			if (!hud || !hud->uiMovie) return;
			hidden = a_hide;
			static constexpr const char* kCrosshair[] = {
				"_root.HUDMovieBaseInstance.CrosshairInstance",
				"_root.HUDMovieBaseInstance.CrosshairAlert",
			};
			const RE::GFxValue visible(!a_hide), alpha(a_hide ? 0.0 : 100.0);
			for (const auto* path : kCrosshair) {
				hud->uiMovie->SetVariable((std::string(path) + "._visible").c_str(), visible);
				hud->uiMovie->SetVariable((std::string(path) + "._alpha").c_str(), alpha);
			}
			hud->uiMovie->SetVariable("_root.HUDMovieBaseInstance.StealthMeterInstance._visible", RE::GFxValue(!a_hide || a_sneaking));
		}
	}

	void Install()
	{
		static InputSink sink;
		if (auto* devices = RE::BSInputDeviceManager::GetSingleton()) devices->AddEventSink(&sink);
		REL::Relocation<std::uintptr_t> menuVtbl{ RE::VTABLE_MenuControls[0] };
		MenuControlsHook::func = menuVtbl.write_vfunc(0x1, MenuControlsHook::thunk);
		REL::Relocation<std::uintptr_t> playerVtbl{ RE::VTABLE_PlayerControls[0] };
		PlayerControlsHook::func = playerVtbl.write_vfunc(0x1, PlayerControlsHook::thunk);
		SKSE::log::info("Steve controls ready: while Steve is shown, Minecraft gets its keys and its HUD replaces Skyrim's");
	}

	void SetFront(bool a_front) { gFront = a_front; }

	void SetViewport(int a_width, int a_height)
	{
		if (a_width > 0 && a_height > 0) gViewW = a_width, gViewH = a_height;
	}

	void Frame()
	{
		const std::uint32_t mc = AvatarLink::McFlags();
		const bool          steve = AvatarRender::SteveShown() && gFront && (mc & AvatarLink::kMcOverlayOn) != 0;
		const bool          active = steve && !AnyBlockingMenuOpen();
		const bool          screen = active && (mc & AvatarLink::kMcScreenOpen) != 0;

		if (steve != gSteveMode) {
			gSteveMode = steve;
			HideHud(steve);
			SKSE::log::info("Steve controls {}", steve ? "on: Minecraft's HUD and keys" : "off: Skyrim's own HUD and keys");
		}
		// Minecraft's temporary "Skyrim menu" button (until each character has only its own menus).
		static std::uint32_t lastMenuSeq = AvatarLink::SkyrimMenuSeq();
		if (const auto seq = AvatarLink::SkyrimMenuSeq(); seq != lastMenuSeq) {
			lastMenuSeq = seq;
			if (auto* queue = RE::UIMessageQueue::GetSingleton(); queue && steve) {
				queue->AddMessage(RE::JournalMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kShow, nullptr);
				SKSE::log::info("Steve controls: Skyrim's menu opened from Minecraft's pause menu");
			}
		}
		if (active != gActive) {
			gActive = active;
			gKeyOwner.fill(Owner::kSkyrim);
			gMouseOwner.fill(Owner::kSkyrim);
			AvatarLink::PushInput(AvatarLink::InputType::kReleaseAll);  // Minecraft lets go of whatever it held
		}
		if (screen && !gScreenOpen) {
			// A Minecraft screen opened: its pointer starts in the middle, where Minecraft puts it.
			gCursorX = gViewW / 2;
			gCursorY = gViewH / 2;
			AvatarLink::PushInput(AvatarLink::InputType::kCursor, 0, gCursorX, gCursorY);
		}
		gScreenOpen = screen;
		if (const bool moves = StevePuppet::Driving(); moves != gMinecraftMoves) {
			gMinecraftMoves = moves;
			SKSE::log::info("Steve controls: movement keys now go to {}", moves ? "Minecraft (its movement moves Steve)" : "Skyrim");
		}
		auto* player = RE::PlayerCharacter::GetSingleton();
		HideCrosshair(steve, player && player->IsSneaking());
	}

	bool Active() { return gActive; }

	bool ScreenOpen() { return gScreenOpen; }

	void Cursor(int& a_x, int& a_y)
	{
		a_x = gCursorX;
		a_y = gCursorY;
	}

	bool ForSkyrim(const RE::InputEvent* a_event) { return OwnerOf(a_event) == Owner::kSkyrim; }
}
