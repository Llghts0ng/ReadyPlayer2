package readyplayer2.minecraft.client.mixin;

import net.minecraft.client.MouseHandler;
import net.minecraft.client.input.MouseButtonInfo;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.Shadow;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;
import readyplayer2.minecraft.client.dragonborn.DragonbornControls;

/** Step 5d-7b2: while the Dragonborn visits, the mouse turns him through Skyrim (its sensitivity, its camera), not here; since 6c-2 its buttons and wheel are Skyrim's too. */
@Mixin(MouseHandler.class)
public abstract class MouseTurnMixin {
	@Shadow private double accumulatedDX;
	@Shadow private double accumulatedDY;

	@Inject(method = "turnPlayer", at = @At("HEAD"), cancellable = true)
	private void readyplayer2$turnInSkyrim(double mousea, CallbackInfo ci) {
		if (DragonbornControls.onTurn(accumulatedDX, accumulatedDY)) ci.cancel();
	}

	/** Step 6c-2: his mouse buttons are Skyrim's (attacks, and clicks in his Skyrim menus). */
	@Inject(method = "onButton", at = @At("HEAD"), cancellable = true)
	private void readyplayer2$buttonForSkyrim(long handle, MouseButtonInfo rawButtonInfo, int action, CallbackInfo ci) {
		if (DragonbornControls.onMouseButton(rawButtonInfo.button(), action)) ci.cancel();
	}

	/** Step 6c-2: so is the wheel (Skyrim's camera zoom, and scrolling in his menus). */
	@Inject(method = "onScroll", at = @At("HEAD"), cancellable = true)
	private void readyplayer2$scrollForSkyrim(long handle, double xoffset, double yoffset, CallbackInfo ci) {
		if (DragonbornControls.onScroll(yoffset)) ci.cancel();
	}
}
