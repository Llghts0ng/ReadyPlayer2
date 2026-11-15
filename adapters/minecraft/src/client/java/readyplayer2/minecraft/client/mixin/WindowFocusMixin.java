// Adapted from SkyCraft's WindowMixin (https://github.com/chasmlol/SkyCraft), Copyright (c) 2026 chasmlol,
// MIT License; see third_party/skycraft.md. Changes for Ready Player-2 are GPL-3.0-or-later.
package readyplayer2.minecraft.client.mixin;

import com.mojang.blaze3d.platform.Window;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;
import readyplayer2.minecraft.client.avatar.SkyrimControls;

/**
 * Step 5e-1: while Skyrim drives Minecraft, Skyrim has the real focus, so Minecraft acts as if it had it too: menus
 * then follow the mouse Skyrim sends, and Minecraft does not pause or throttle itself for being in the background.
 */
@Mixin(Window.class)
public abstract class WindowFocusMixin {
	@Inject(method = "isFocused", at = @At("HEAD"), cancellable = true)
	private void readyplayer2$focusedWhileSkyrimDrives(CallbackInfoReturnable<Boolean> cir) {
		if (SkyrimControls.active()) cir.setReturnValue(true);
	}

	@Inject(method = "isIconified", at = @At("HEAD"), cancellable = true)
	private void readyplayer2$notMinimizedWhileSkyrimDrives(CallbackInfoReturnable<Boolean> cir) {
		if (SkyrimControls.active()) cir.setReturnValue(false);
	}
}
