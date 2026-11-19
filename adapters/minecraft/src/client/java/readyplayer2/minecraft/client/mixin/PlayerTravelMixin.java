package readyplayer2.minecraft.client.mixin;

import net.minecraft.world.entity.player.Player;
import net.minecraft.world.phys.Vec3;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;
import readyplayer2.minecraft.client.dragonborn.DragonbornVisit;

/** Step 5d-7b: while the Dragonborn visits Minecraft, Skyrim's movement takes the place of our player's own. */
@Mixin(Player.class)
public abstract class PlayerTravelMixin {
	@Inject(method = "travel", at = @At("HEAD"), cancellable = true)
	private void readyplayer2$skyrimMoves(Vec3 input, CallbackInfo ci) {
		if (DragonbornVisit.travel((Player) (Object) this)) ci.cancel();
	}
}
