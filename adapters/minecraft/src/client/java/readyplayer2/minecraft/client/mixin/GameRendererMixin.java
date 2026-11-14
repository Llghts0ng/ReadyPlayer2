package readyplayer2.minecraft.client.mixin;

import net.minecraft.client.renderer.GameRenderer;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;
import readyplayer2.minecraft.client.background.ClientBackgroundMode;

/** Background mode: skip drawing the 3D world. Menus and the GUI layer still draw. */
@Mixin(GameRenderer.class)
public abstract class GameRendererMixin {
	@Inject(method = "renderLevel", at = @At("HEAD"), cancellable = true)
	private void readyplayer2$skipWorldInBackground(CallbackInfo ci) {
		if (ClientBackgroundMode.active()) ci.cancel();
	}
}
