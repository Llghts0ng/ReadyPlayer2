package readyplayer2.minecraft.client.mixin;

import net.minecraft.client.Minecraft;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;
import readyplayer2.minecraft.client.background.ClientBackgroundMode;

/**
 * Background mode: the game never pauses itself for losing focus (the player is in the other game). Done here instead of
 * switching off the player's "pause on lost focus" setting, which stayed off when Minecraft closed during a trip. Also
 * while Skyrim is connected through the avatar link.
 */
@Mixin(Minecraft.class)
public abstract class PauseWhileAwayMixin {
	@Inject(method = "pauseIfInactive", at = @At("HEAD"), cancellable = true)
	private void readyplayer2$noPauseInBackground(CallbackInfo ci) {
		// Also whenever Skyrim is connected (owner, November 18: the two games run side by side in tests, and F3+P, which
		// turns pausing off by hand, does not work on the owner's keyboard).
		if (ClientBackgroundMode.active() || readyplayer2.minecraft.client.avatar.AvatarLink.active()) ci.cancel();
	}
}
