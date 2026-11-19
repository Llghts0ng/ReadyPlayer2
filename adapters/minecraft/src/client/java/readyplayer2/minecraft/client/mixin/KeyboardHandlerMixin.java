package readyplayer2.minecraft.client.mixin;

import net.minecraft.client.KeyboardHandler;
import net.minecraft.client.input.KeyEvent;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;
import readyplayer2.minecraft.client.dragonborn.DragonbornControls;

/** Step 5d-7b2: while our window drives the visiting Dragonborn, Skyrim's movement keys go to Skyrim, not to Minecraft. */
@Mixin(KeyboardHandler.class)
public abstract class KeyboardHandlerMixin {
	@Inject(method = "keyPress", at = @At("HEAD"), cancellable = true)
	private void readyplayer2$keysForSkyrim(long handle, int action, KeyEvent event, CallbackInfo ci) {
		if (DragonbornControls.onKey(action, event.key())) ci.cancel();
	}
}
