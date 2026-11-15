package readyplayer2.minecraft.client.mixin;

import net.minecraft.client.gui.Hud;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;
import readyplayer2.minecraft.client.avatar.SkyrimControls;

/**
 * Step 5e-1: Minecraft's vignette (the dark screen edges) is a lighting effect of Minecraft's world, not HUD; over
 * Skyrim's picture it would only darken Skyrim. Left out while Skyrim shows the HUD (the player's setting is kept).
 */
@Mixin(Hud.class)
public abstract class HudVignetteMixin {
	@Inject(method = "extractVignette", at = @At("HEAD"), cancellable = true)
	private void readyplayer2$noVignetteOverSkyrim(CallbackInfo ci) {
		if (SkyrimControls.active()) ci.cancel();
	}
}
