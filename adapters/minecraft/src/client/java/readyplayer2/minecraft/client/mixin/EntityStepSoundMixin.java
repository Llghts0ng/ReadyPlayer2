package readyplayer2.minecraft.client.mixin;

import net.minecraft.client.player.LocalPlayer;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.level.block.state.BlockState;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.ModifyVariable;
import readyplayer2.minecraft.client.visit.SkyrimGround;
import readyplayer2.minecraft.client.visit.SteveVisit;

/**
 * Step 5e-3: Steve's footsteps on Skyrim's ground. Entity.applyMovementEmissionAndPlaySound gets the block under the
 * player and plays its step sound unless it is air; in Skyrim it always is, so it gets the block Skyrim's ground stands
 * for instead (SkyrimGround). Everything else in Minecraft's footstep rules (step distance, sneaking is silent, swimming
 * sounds, landing) is unchanged.
 */
@Mixin(Entity.class)
public abstract class EntityStepSoundMixin {
	@ModifyVariable(method = "applyMovementEmissionAndPlaySound", at = @At("HEAD"), argsOnly = true)
	private BlockState readyplayer2$skyrimGround(BlockState state) {
		if (!state.isAir() || !((Object) this instanceof LocalPlayer) || !SteveVisit.moving()) return state;
		BlockState ground = SkyrimGround.underSteve();
		return ground != null ? ground : state;
	}
}
