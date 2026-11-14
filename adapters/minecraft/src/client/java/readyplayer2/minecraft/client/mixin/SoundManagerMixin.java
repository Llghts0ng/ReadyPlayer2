package readyplayer2.minecraft.client.mixin;

import net.minecraft.client.resources.sounds.SoundInstance;
import net.minecraft.client.sounds.SoundEngine;
import net.minecraft.client.sounds.SoundManager;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;
import readyplayer2.minecraft.client.background.ClientBackgroundMode;

/**
 * Background mode: block every sound request at the source, so nothing is loaded, decoded, or mixed.
 * The audio device itself stays open, because removing it can crash games (master design 4.11).
 */
@Mixin(SoundManager.class)
public abstract class SoundManagerMixin {
	@Inject(method = "play", at = @At("HEAD"), cancellable = true)
	private void readyplayer2$blockSoundsInBackground(SoundInstance sound, CallbackInfoReturnable<SoundEngine.PlayResult> cir) {
		if (ClientBackgroundMode.active()) cir.setReturnValue(SoundEngine.PlayResult.NOT_STARTED);
	}
}
