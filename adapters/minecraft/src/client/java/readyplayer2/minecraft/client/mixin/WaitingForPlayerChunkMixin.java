// Adapted from SkyCraft's client/mixin/WaitingForPlayerChunkMixin.java (https://github.com/chasmlol/SkyCraft), Copyright
// (c) 2026 chasmlol, MIT License; see third_party/skycraft.md. Changes for Ready Player-2 are GPL-3.0-or-later.
package readyplayer2.minecraft.client.mixin;

import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;
import readyplayer2.minecraft.client.background.ClientBackgroundMode;

/**
 * The "Loading terrain" screen waits until the player's chunk has been prepared for drawing. In background mode
 * Minecraft draws no world, so that never happens and the screen stayed until its 30-second timeout (Phase 1b's known
 * issue). Don't wait for it then.
 */
@Mixin(targets = "net.minecraft.client.multiplayer.LevelLoadTracker$WaitingForPlayerChunk")
public abstract class WaitingForPlayerChunkMixin {
	@Inject(method = "isReady", at = @At("HEAD"), cancellable = true)
	private void readyplayer2$readyInBackground(CallbackInfoReturnable<Boolean> cir) {
		if (ClientBackgroundMode.active()) cir.setReturnValue(true);
	}
}
