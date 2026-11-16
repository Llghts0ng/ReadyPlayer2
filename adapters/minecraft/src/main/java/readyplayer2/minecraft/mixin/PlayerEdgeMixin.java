// Adapted from SkyCraft's mixin/PlayerEdgeMixin.java (https://github.com/chasmlol/SkyCraft), Copyright (c) 2026 chasmlol,
// MIT License; see third_party/skycraft.md. Changes for Ready Player-2 are GPL-3.0-or-later.
package readyplayer2.minecraft.mixin;

import net.minecraft.world.entity.MoverType;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.phys.Vec3;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;
import readyplayer2.minecraft.background.BackgroundMode;

/**
 * Step 5e-4: crouching does not stop at edges while away. Minecraft finds edges by looking for blocks under the player;
 * Skyrim's ground is not blocks (Steve collides with its triangles), so every direction looked like a drop and crouching
 * froze him. Applies on both sides: the server repeats each move and must agree with the client.
 */
@Mixin(Player.class)
public abstract class PlayerEdgeMixin {
	@Inject(method = "maybeBackOffFromEdge", at = @At("HEAD"), cancellable = true)
	private void readyplayer2$crouchAnywhereWhileAway(Vec3 delta, MoverType moverType, CallbackInfoReturnable<Vec3> cir) {
		if (((Player) (Object) this).level().dimension().equals(BackgroundMode.AWAY)) cir.setReturnValue(delta);
	}
}
