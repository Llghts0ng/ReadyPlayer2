// Adapted from SkyCraft's InputConstantsMixin (https://github.com/chasmlol/SkyCraft), Copyright (c) 2026 chasmlol,
// MIT License; see third_party/skycraft.md. Changes for Ready Player-2 are GPL-3.0-or-later.
package readyplayer2.minecraft.client.mixin;

import com.mojang.blaze3d.platform.InputConstants;
import com.mojang.blaze3d.platform.Window;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;
import readyplayer2.minecraft.client.avatar.SkyrimControls;
import readyplayer2.minecraft.client.avatar.SkyrimInput;

/** Step 5e-1: while Skyrim drives Minecraft, key state comes from Skyrim and the real mouse pointer is left alone. */
@Mixin(InputConstants.class)
public abstract class InputConstantsMixin {
	@Inject(method = "isKeyDown", at = @At("HEAD"), cancellable = true)
	private static void readyplayer2$isKeyDown(int key, CallbackInfoReturnable<Boolean> cir) {
		if (SkyrimControls.active()) cir.setReturnValue(SkyrimInput.isKeyDown(key));
	}

	@Inject(method = "grabMouse", at = @At("HEAD"), cancellable = true)
	private static void readyplayer2$grabMouse(Window window, double xpos, double ypos, CallbackInfo ci) {
		if (SkyrimControls.active()) ci.cancel();
	}

	@Inject(method = "releaseMouse", at = @At("HEAD"), cancellable = true)
	private static void readyplayer2$releaseMouse(Window window, double xpos, double ypos, CallbackInfo ci) {
		if (SkyrimControls.active()) ci.cancel();
	}
}
