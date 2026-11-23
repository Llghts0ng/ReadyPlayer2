package readyplayer2.minecraft.mixin;

import net.minecraft.server.level.ServerLevel;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.damagesource.DamageSource;
import net.minecraft.world.entity.player.Player;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;
import readyplayer2.minecraft.combat.DragonbornCombat;

/**
 * Step 6d-3: a hit on a visiting Dragonborn goes to his own Skyrim instead of his Minecraft health. {@code actuallyHurt} runs
 * after Minecraft has decided the hit (hurt cooldown, difficulty, a held shield) and before its armour and the health change,
 * so the hurt flash, knockback and sounds still happen here, and Skyrim's armour is the only armour applied.
 */
@Mixin(Player.class)
public abstract class PlayerHurtMixin {
	@Inject(method = "actuallyHurt", at = @At("HEAD"), cancellable = true)
	private void readyplayer2$skyrimTakesTheHit(ServerLevel level, DamageSource source, float damage, CallbackInfo ci) {
		if ((Object) this instanceof ServerPlayer player && DragonbornCombat.handOver(player, source, damage)) ci.cancel();
	}
}
