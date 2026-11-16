// Adapted from SkyCraft's InputBridge (https://github.com/chasmlol/SkyCraft), Copyright (c) 2026 chasmlol,
// MIT License; see third_party/skycraft.md. Changes for Ready Player-2 are GPL-3.0-or-later.
package readyplayer2.minecraft.client.avatar;

import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.screens.PauseScreen;
import net.minecraft.client.input.KeyEvent;
import net.minecraft.client.input.MouseButtonInfo;
import org.lwjgl.sdl.SDLKeyboard;

/**
 * Step 5e-1: keys and mouse pressed in Skyrim, played into Minecraft's own input handlers as if its window had
 * focus. Skyrim decides which keys are Minecraft's (adapters/skyrim/src/SteveControls.cpp). A virtual keyboard
 * keeps InputConstants.isKeyDown() working (shift-clicking in the inventory, for example).
 */
public final class SkyrimInput {
	private static final boolean[] KEYS = new boolean[512];
	private static final boolean[] BUTTONS = new boolean[8];
	private static double cursorX, cursorY;
	private static int modifiers;

	private SkyrimInput() {}

	public static boolean isKeyDown(int scancode) {
		return scancode >= 0 && scancode < KEYS.length && KEYS[scancode];
	}

	static void drain(Minecraft minecraft) {
		AvatarLink.drainInput((type, code, a, b, c) -> dispatch(minecraft, type, code, a, b, c));
	}

	private static void dispatch(Minecraft minecraft, int type, int code, int a, int b, int c) {
		long handle = minecraft.getWindow().handle();
		switch (type) {
			case AvatarProto.IN_KEY -> key(minecraft, handle, code, a != 0);
			case AvatarProto.IN_MOUSE_BUTTON -> {
				if (code <= 0 || code >= BUTTONS.length) return;
				BUTTONS[code] = a != 0;
				minecraft.mouseHandler.onButton(handle, new MouseButtonInfo(code, modifiers), a != 0 ? 1 : 0);
			}
			case AvatarProto.IN_SCROLL -> minecraft.mouseHandler.onScroll(handle, 0.0, a / 120.0);
			case AvatarProto.IN_CURSOR -> {
				double dx = a - cursorX, dy = b - cursorY;
				cursorX = a;
				cursorY = b;
				minecraft.mouseHandler.onMove(handle, a, b, dx, dy);
			}
			case AvatarProto.IN_TEXT -> {
				if (minecraft.gui.screen() != null) minecraft.keyboardHandler.textInput(handle, new String(Character.toChars(a)));
			}
			case AvatarProto.IN_RELEASE_ALL -> releaseAll(minecraft);
			case AvatarProto.IN_HURT -> readyplayer2.minecraft.client.visit.SkyrimPeople.hurt(code, a / 100.0F, b, c);  // step 5e-2
			case AvatarProto.IN_OPEN_MENU -> {
				if (minecraft.gui.screen() == null && minecraft.player != null) {
					releaseAll(minecraft);
					minecraft.gui.setScreen(new PauseScreen(true));
				}
			}
			default -> {}
		}
	}

	private static void key(Minecraft minecraft, long handle, int scancode, boolean down) {
		if (scancode <= 0 || scancode >= KEYS.length) return;
		boolean wasDown = KEYS[scancode];
		KEYS[scancode] = down;
		updateModifiers();
		int action = down ? (wasDown ? -1 : 1) : 0;  // -1: held down (repeat), as KeyboardHandler expects
		int keycode = SDLKeyboard.SDL_GetKeyFromScancode(scancode, (short) modifiers, true);
		minecraft.keyboardHandler.keyPress(handle, action, new KeyEvent(scancode, keycode, modifiers));
	}

	private static void updateModifiers() {
		int m = 0;
		if (KEYS[225]) m |= 0x0001;  // SDL_KMOD_LSHIFT
		if (KEYS[229]) m |= 0x0002;  // SDL_KMOD_RSHIFT
		if (KEYS[224]) m |= 0x0040;  // SDL_KMOD_LCTRL
		if (KEYS[228]) m |= 0x0080;  // SDL_KMOD_RCTRL
		if (KEYS[226]) m |= 0x0100;  // SDL_KMOD_LALT
		if (KEYS[230]) m |= 0x0200;  // SDL_KMOD_RALT
		modifiers = m;
	}

	/** Lets go of every key and button we think is held (Skyrim stopped driving, or asked us to). */
	static void releaseAll(Minecraft minecraft) {
		long handle = minecraft.getWindow().handle();
		for (int sc = 0; sc < KEYS.length; sc++) {
			if (!KEYS[sc]) continue;
			KEYS[sc] = false;
			updateModifiers();
			minecraft.keyboardHandler.keyPress(handle, 0, new KeyEvent(sc, SDLKeyboard.SDL_GetKeyFromScancode(sc, (short) 0, true), modifiers));
		}
		for (int button = 1; button < BUTTONS.length; button++) {
			if (!BUTTONS[button]) continue;
			BUTTONS[button] = false;
			minecraft.mouseHandler.onButton(handle, new MouseButtonInfo(button, 0), 0);
		}
	}
}
