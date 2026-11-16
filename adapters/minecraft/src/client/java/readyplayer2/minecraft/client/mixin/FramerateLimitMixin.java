package readyplayer2.minecraft.client.mixin;

import com.mojang.blaze3d.platform.FramerateLimitTracker;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;
import readyplayer2.minecraft.client.avatar.SkyrimControls;
import readyplayer2.minecraft.client.background.ClientBackgroundMode;

/**
 * Frame rate while away (master design 4.11). While Skyrim shows Minecraft's HUD and Steve (step 5e-1), Minecraft runs at
 * least 120 frames a second, so neither lags behind Skyrim. Otherwise in background mode it is capped at 10, since nothing
 * of Minecraft is on screen. The cap is applied here, never by changing the player's own frame-rate setting (owner's
 * test, November 15, 2026: a session that ended during a trip left the setting at 10).
 */
@Mixin(FramerateLimitTracker.class)
public abstract class FramerateLimitMixin {
	private static final int SHOWN_IN_SKYRIM_FPS = 120;
	private static final int BACKGROUND_FPS = 10;

	@Inject(method = "getFramerateLimit", at = @At("RETURN"), cancellable = true)
	private void readyplayer2$frameRateWhileAway(CallbackInfoReturnable<Integer> cir) {
		if (SkyrimControls.active()) {
			if (cir.getReturnValueI() < SHOWN_IN_SKYRIM_FPS) cir.setReturnValue(SHOWN_IN_SKYRIM_FPS);
		} else if (ClientBackgroundMode.active()) {
			cir.setReturnValue(BACKGROUND_FPS);
		}
	}
}
