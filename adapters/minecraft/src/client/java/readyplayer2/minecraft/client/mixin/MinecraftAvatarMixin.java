package readyplayer2.minecraft.client.mixin;

import net.minecraft.client.Minecraft;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;
import readyplayer2.minecraft.client.avatar.AvatarStream;
import readyplayer2.minecraft.client.avatar.SkyrimControls;

/**
 * Step 5b: send Steve's posed body to Skyrim once per frame of Minecraft's main loop.
 * Step 5e-1: before the frame, play Skyrim's input into Minecraft; after drawing, send Minecraft's HUD to Skyrim.
 */
@Mixin(Minecraft.class)
public abstract class MinecraftAvatarMixin {
	@Inject(method = "runTick", at = @At("HEAD"))
	private void readyplayer2$inputFromSkyrim(CallbackInfo ci) {
		SkyrimControls.beginFrame((Minecraft) (Object) this);
	}

	@Inject(method = "renderFrame", at = @At(value = "INVOKE", target = "Lnet/minecraft/client/renderer/GameRenderer;render()V"))
	private void readyplayer2$dragonbornControls(CallbackInfo ci) {
		readyplayer2.minecraft.client.dragonborn.DragonbornControls.beforeRender((Minecraft) (Object) this);  // step 5d-7b2
		readyplayer2.minecraft.client.dragonborn.SkyrimInterface.beforeRender((Minecraft) (Object) this);  // step 6c-1
	}

	@Inject(method = "renderFrame", at = @At(value = "INVOKE", target = "Lnet/minecraft/client/renderer/GameRenderer;render()V", shift = At.Shift.AFTER))
	private void readyplayer2$hudToSkyrim(CallbackInfo ci) {
		SkyrimControls.afterRender((Minecraft) (Object) this);
	}

	@Inject(method = "runTick", at = @At("TAIL"))
	private void readyplayer2$streamAvatar(CallbackInfo ci) {
		AvatarStream.frame((Minecraft) (Object) this);
	}
}
