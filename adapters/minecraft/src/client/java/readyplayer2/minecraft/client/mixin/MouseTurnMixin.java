package readyplayer2.minecraft.client.mixin;

import net.minecraft.client.MouseHandler;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.Shadow;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;
import readyplayer2.minecraft.client.dragonborn.DragonbornControls;

/** Step 5d-7b2: while the Dragonborn visits, the mouse turns him through Skyrim (its sensitivity, its camera), not here. */
@Mixin(MouseHandler.class)
public abstract class MouseTurnMixin {
	@Shadow private double accumulatedDX;
	@Shadow private double accumulatedDY;

	@Inject(method = "turnPlayer", at = @At("HEAD"), cancellable = true)
	private void readyplayer2$turnInSkyrim(double mousea, CallbackInfo ci) {
		if (DragonbornControls.onTurn(accumulatedDX, accumulatedDY)) ci.cancel();
	}
}
