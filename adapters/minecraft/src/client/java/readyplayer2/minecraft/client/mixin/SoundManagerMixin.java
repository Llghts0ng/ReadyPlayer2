package readyplayer2.minecraft.client.mixin;

import net.minecraft.client.resources.sounds.SoundInstance;
import net.minecraft.client.sounds.SoundEngine;
import net.minecraft.client.sounds.SoundManager;
import net.minecraft.sounds.SoundSource;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;
import readyplayer2.minecraft.client.avatar.SkyrimControls;
import readyplayer2.minecraft.client.background.ClientBackgroundMode;

/**
 * Background mode: block every sound request at the source, so nothing is loaded, decoded, or mixed.
 * The audio device itself stays open, because removing it can crash games (master design 4.11).
 *
 * <p>Step 5e-3: while Steve is in Skyrim (Skyrim drives Minecraft's input), Steve's own sounds play: Minecraft's
 * "Players" category (footsteps, hurt, eating, swings and hits, splashes, picking items up, armour) and its menu
 * clicks ("UI"). Everything else (music, weather, ambience, blocks, creatures) stays off; Skyrim has its own world
 * sounds. Minecraft's listener follows his camera every frame (its camera is updated even while no world is drawn).
 */
@Mixin(SoundManager.class)
public abstract class SoundManagerMixin {
	@Inject(method = "play", at = @At("HEAD"), cancellable = true)
	private void readyplayer2$blockSoundsInBackground(SoundInstance sound, CallbackInfoReturnable<SoundEngine.PlayResult> cir) {
		if (SkyrimControls.active()) {
			SoundSource source = sound.getSource();
			if (source != SoundSource.PLAYERS && source != SoundSource.UI) cir.setReturnValue(SoundEngine.PlayResult.NOT_STARTED);
			return;
		}
		if (ClientBackgroundMode.active()) cir.setReturnValue(SoundEngine.PlayResult.NOT_STARTED);
	}
}
