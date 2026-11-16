// Adapted from SkyCraft's mixin/MinecraftServerFlightMixin.java (https://github.com/chasmlol/SkyCraft), Copyright (c) 2026
// chasmlol, MIT License; see third_party/skycraft.md. Changes for Ready Player-2 are GPL-3.0-or-later.
package readyplayer2.minecraft.mixin;

import net.minecraft.server.MinecraftServer;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;
import readyplayer2.minecraft.background.BackgroundMode;

/**
 * Step 5e-4: a player away visiting Skyrim stands on Skyrim's ground, which only their own game knows; to this server
 * they seem to hover in an empty dimension and would be kicked for flying. Their own client keeps them on the ground.
 */
@Mixin(MinecraftServer.class)
public abstract class MinecraftServerFlightMixin {
	@Inject(method = "allowFlight", at = @At("HEAD"), cancellable = true)
	private void readyplayer2$visitorsStandOnTheirWorld(CallbackInfoReturnable<Boolean> cir) {
		if (BackgroundMode.anyoneAway()) cir.setReturnValue(true);
	}
}
