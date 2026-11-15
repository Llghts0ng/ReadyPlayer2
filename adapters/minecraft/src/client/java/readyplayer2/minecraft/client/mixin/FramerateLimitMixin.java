package readyplayer2.minecraft.client.mixin;

import com.mojang.blaze3d.platform.FramerateLimitTracker;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;
import readyplayer2.minecraft.client.avatar.SkyrimControls;

/**
 * Step 5e-1: while Skyrim shows Minecraft's HUD and Steve, Minecraft runs at least 120 frames a second, so neither
 * lags behind Skyrim. Background mode's 10 fps cap (4.11) applies only while nothing of Minecraft is on screen.
 */
@Mixin(FramerateLimitTracker.class)
public abstract class FramerateLimitMixin {
	private static final int SHOWN_IN_SKYRIM_FPS = 120;

	@Inject(method = "getFramerateLimit", at = @At("RETURN"), cancellable = true)
	private void readyplayer2$fullRateWhileShownInSkyrim(CallbackInfoReturnable<Integer> cir) {
		if (SkyrimControls.active() && cir.getReturnValueI() < SHOWN_IN_SKYRIM_FPS) cir.setReturnValue(SHOWN_IN_SKYRIM_FPS);
	}
}
