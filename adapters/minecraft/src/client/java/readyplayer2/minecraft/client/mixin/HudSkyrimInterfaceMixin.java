package readyplayer2.minecraft.client.mixin;

import net.minecraft.client.DeltaTracker;
import net.minecraft.client.gui.GuiGraphicsExtractor;
import net.minecraft.client.gui.Hud;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;
import readyplayer2.minecraft.client.dragonborn.SkyrimInterface;

/**
 * Step 6c-1: while the Dragonborn visits, Skyrim's interface replaces Minecraft's crosshair, hotbar (with hearts, hunger,
 * armour and experience) and status effects; Skyrim's picture is drawn where the hotbar would be, so camera overlays stay
 * below it and chat, titles and screens above it.
 */
@Mixin(Hud.class)
public abstract class HudSkyrimInterfaceMixin {
	@Inject(method = "extractCrosshair", at = @At("HEAD"), cancellable = true)
	private void readyplayer2$skyrimCrosshair(CallbackInfo ci) {
		if (SkyrimInterface.shown()) ci.cancel();
	}

	@Inject(method = "extractHotbarAndDecorations", at = @At("HEAD"), cancellable = true)
	private void readyplayer2$skyrimHud(GuiGraphicsExtractor graphics, DeltaTracker deltaTracker, CallbackInfo ci) {
		if (!SkyrimInterface.shown()) return;
		SkyrimInterface.draw(graphics);
		ci.cancel();
	}

	@Inject(method = "extractEffects", at = @At("HEAD"), cancellable = true)
	private void readyplayer2$noEffects(CallbackInfo ci) {
		if (SkyrimInterface.shown()) ci.cancel();
	}
}
