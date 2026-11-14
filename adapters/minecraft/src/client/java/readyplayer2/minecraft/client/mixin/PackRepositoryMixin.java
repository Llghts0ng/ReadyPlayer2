package readyplayer2.minecraft.client.mixin;

import java.util.Arrays;
import java.util.LinkedHashSet;
import java.util.Set;
import net.minecraft.client.resources.ClientPackSource;
import net.minecraft.server.packs.repository.PackRepository;
import net.minecraft.server.packs.repository.RepositorySource;
import org.spongepowered.asm.mixin.Final;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.Mutable;
import org.spongepowered.asm.mixin.Shadow;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;
import readyplayer2.minecraft.client.SampledPackSource;

/**
 * Adds the sampled resource pack to the client's resource pack list. Fabric API can only add packs
 * that ship inside a mod, and sampled files must never ship (master design 4.10), so this hooks in
 * where Minecraft builds its list of pack sources.
 */
@Mixin(PackRepository.class)
public abstract class PackRepositoryMixin {
	@Shadow @Final @Mutable private Set<RepositorySource> sources;

	@Inject(method = "<init>", at = @At("RETURN"))
	private void readyplayer2$addSampledPack(RepositorySource[] given, CallbackInfo ci) {
		// Only the client's resource pack repository includes the vanilla client pack source.
		if (Arrays.stream(given).noneMatch(source -> source instanceof ClientPackSource)) return;
		Set<RepositorySource> withSamples = new LinkedHashSet<>(sources);
		withSamples.add(new SampledPackSource());
		sources = withSamples;
	}
}
