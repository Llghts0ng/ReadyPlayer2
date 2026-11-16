// Adapted from SkyCraft's client/mixin/EntityCollideMixin.java (https://github.com/chasmlol/SkyCraft), Copyright (c) 2026
// chasmlol, MIT License; see third_party/skycraft.md. Changes for Ready Player-2 are GPL-3.0-or-later.
package readyplayer2.minecraft.client.mixin;

import net.minecraft.client.player.LocalPlayer;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.phys.Vec3;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;
import readyplayer2.minecraft.client.visit.SkyrimCollider;
import readyplayer2.minecraft.client.visit.SteveVisit;

/**
 * Step 5e-4: after Minecraft has collided Steve's movement with its own blocks, collide it with Skyrim's exact triangles
 * too, while he is away visiting Skyrim. Minecraft's own step-up, onGround, fall damage and sprint rules follow from it.
 */
@Mixin(Entity.class)
public abstract class EntityCollideMixin {
	@Inject(method = "collide", at = @At("RETURN"), cancellable = true)
	private void readyplayer2$skyrimCollision(Vec3 movement, CallbackInfoReturnable<Vec3> cir) {
		if ((Object) this instanceof LocalPlayer player && !player.noPhysics && SteveVisit.collidesWithSkyrim(player)) {
			cir.setReturnValue(SkyrimCollider.collide(player, cir.getReturnValue()));
		}
	}
}
