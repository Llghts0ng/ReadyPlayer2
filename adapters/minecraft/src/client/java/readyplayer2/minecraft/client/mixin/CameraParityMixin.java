package readyplayer2.minecraft.client.mixin;

import net.minecraft.client.Camera;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.Shadow;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;
import readyplayer2.minecraft.client.avatar.AvatarLink;
import readyplayer2.minecraft.client.dragonborn.DragonbornControls;

/**
 * Camera parity (owner, November 20, 2026: "because you are the dragon born in mc you should have the dragon borns camera"):
 * while the Dragonborn visits, our camera sits exactly where Skyrim's camera is (its over-the-shoulder place and distance,
 * first person too), not at Minecraft's own third-person place behind the player. Direction already follows Skyrim's.
 */
@Mixin(Camera.class)
public abstract class CameraParityMixin {
	@Shadow protected abstract void setPosition(double x, double y, double z);

	@Inject(method = "alignWithEntity", at = @At("TAIL"))
	private void readyplayer2$skyrimCamera(float partialTicks, CallbackInfo ci) {
		AvatarLink.DragonVisit v = DragonbornControls.shownVisit();  // blended place (VisitSmoothing), as his body
		if (v != null && v.hasCamera()) setPosition(v.camX(), v.camY(), v.camZ());
	}
}
