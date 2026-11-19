package readyplayer2.minecraft.mixin;

import net.minecraft.server.level.ServerPlayer;
import net.minecraft.server.network.ServerGamePacketListenerImpl;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.level.LevelReader;
import net.minecraft.world.phys.AABB;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;
import readyplayer2.minecraft.visit.DragonbornGuest;

/**
 * Step 5d-7: the visiting Dragonborn's moves come from Skyrim's physics, whose body shapes differ a little from Minecraft's
 * player box. Minecraft's server sends a player back without a log line whenever a move makes his box touch a block it did
 * not touch before; for him that happened on most jumps onto blocks and landings (the stutter). Skipped for players whose
 * client says they are the visiting Dragonborn ({@code DragonbornGuest}).
 */
@Mixin(ServerGamePacketListenerImpl.class)
public abstract class ServerMoveCheckMixin {
	@Inject(method = "isEntityCollidingWithAnythingNew", at = @At("HEAD"), cancellable = true)
	private void readyplayer2$skyrimMovesTheDragonborn(LevelReader level, Entity entity, AABB oldAABB, double x, double y, double z, CallbackInfoReturnable<Boolean> cir) {
		if (entity instanceof ServerPlayer player && DragonbornGuest.isVisiting(player.getUUID())) cir.setReturnValue(false);
	}
}
