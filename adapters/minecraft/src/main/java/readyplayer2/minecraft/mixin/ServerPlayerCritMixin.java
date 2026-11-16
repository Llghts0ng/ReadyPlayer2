// Adapted from SkyCraft's mixin/ServerPlayerMixin.java (https://github.com/chasmlol/SkyCraft), Copyright (c) 2026 chasmlol,
// MIT License; see third_party/skycraft.md. Changes for Ready Player-2 are GPL-3.0-or-later.
package readyplayer2.minecraft.mixin;

import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.entity.Entity;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;
import readyplayer2.minecraft.combat.SkyrimCombat;

/** Step 5e-2: Minecraft's critical hits on a Skyrim person are flagged, so Skyrim staggers them. */
@Mixin(ServerPlayer.class)
public abstract class ServerPlayerCritMixin {
	@Inject(method = "crit", at = @At("HEAD"))
	private void readyplayer2$critSkyrim(Entity entity, CallbackInfo ci) {
		SkyrimCombat.markCritical(entity);
	}
}
