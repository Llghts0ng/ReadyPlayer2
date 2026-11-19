package readyplayer2.minecraft.client.mixin;

import net.minecraft.client.multiplayer.ClientLevel;
import net.minecraft.core.BlockPos;
import net.minecraft.world.level.ChunkPos;
import net.minecraft.world.level.block.state.BlockState;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;
import readyplayer2.minecraft.client.dragonborn.TerrainSender;

/**
 * Step 5d-7c: tells {@link TerrainSender} which sections changed while the Dragonborn visits, so only those are built and
 * sent to Skyrim again. {@code sendBlockUpdated} runs for every block change in the client's level (our own digging and
 * building, the server's block updates, explosions); {@code onChunkLoaded} when a whole chunk arrives from the server.
 */
@Mixin(ClientLevel.class)
public abstract class TerrainChangeMixin {
	@Inject(method = "sendBlockUpdated", at = @At("TAIL"))
	private void readyplayer2$blockChanged(BlockPos pos, BlockState old, BlockState current, int flags, CallbackInfo ci) {
		if (old != current) TerrainSender.blockChanged(pos);
	}

	@Inject(method = "onChunkLoaded", at = @At("TAIL"))
	private void readyplayer2$chunkLoaded(ChunkPos pos, CallbackInfo ci) {
		TerrainSender.chunkLoaded(pos.x(), pos.z());
	}
}
