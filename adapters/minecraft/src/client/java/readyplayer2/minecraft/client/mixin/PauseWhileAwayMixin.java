package readyplayer2.minecraft.client.mixin;

import net.minecraft.client.Minecraft;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;
import readyplayer2.minecraft.client.background.ClientBackgroundMode;

/**
 * Background mode: the game never pauses itself for losing focus (the player is in the other game). Done here instead of
 * switching off the player's "pause on lost focus" setting, which stayed off when Minecraft closed during a trip.
 */
@Mixin(Minecraft.class)
public abstract class PauseWhileAwayMixin {
	@Inject(method = "pauseIfInactive", at = @At("HEAD"), cancellable = true)
	private void readyplayer2$noPauseInBackground(CallbackInfo ci) {
		if (ClientBackgroundMode.active()) ci.cancel();
	}
}
