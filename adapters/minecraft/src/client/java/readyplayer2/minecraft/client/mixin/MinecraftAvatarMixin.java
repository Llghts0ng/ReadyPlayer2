package readyplayer2.minecraft.client.mixin;

import net.minecraft.client.Minecraft;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;
import readyplayer2.minecraft.client.avatar.AvatarStream;

/** Step 5b: send Steve's posed body to Skyrim once per frame of Minecraft's main loop. */
@Mixin(Minecraft.class)
public abstract class MinecraftAvatarMixin {
	@Inject(method = "runTick", at = @At("TAIL"))
	private void readyplayer2$streamAvatar(CallbackInfo ci) {
		AvatarStream.frame((Minecraft) (Object) this);
	}
}
