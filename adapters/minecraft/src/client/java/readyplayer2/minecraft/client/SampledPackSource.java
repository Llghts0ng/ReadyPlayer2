package readyplayer2.minecraft.client;

import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Optional;
import java.util.function.Consumer;
import net.minecraft.network.chat.Component;
import net.minecraft.server.packs.PackLocationInfo;
import net.minecraft.server.packs.PackSelectionConfig;
import net.minecraft.server.packs.PackType;
import net.minecraft.server.packs.PathPackResources;
import net.minecraft.server.packs.repository.Pack;
import net.minecraft.server.packs.repository.PackSource;
import net.minecraft.server.packs.repository.RepositorySource;
import readyplayer2.minecraft.ReadyPlayer2;
import readyplayer2.minecraft.sampling.SampleCache;

/** Offers the cache's sampled resource pack to Minecraft as an always-on pack. */
public class SampledPackSource implements RepositorySource {
	@Override
	public void loadPacks(Consumer<Pack> consumer) {
		Path folder = SampleCache.resourcePack();
		if (!Files.isRegularFile(folder.resolve("pack.mcmeta"))) {
			ReadyPlayer2.LOGGER.info("No sampled resource pack at {}; run the importer to create it.", folder);
			return;
		}
		PackLocationInfo info = new PackLocationInfo("readyplayer2/samples",
				Component.literal("Ready Player-2 samples"), PackSource.BUILT_IN, Optional.empty());
		Pack pack = Pack.readMetaAndCreate(info, new PathPackResources.PathResourcesSupplier(folder),
				PackType.CLIENT_RESOURCES, new PackSelectionConfig(true, Pack.Position.TOP, false));
		if (pack != null) consumer.accept(pack);
	}
}
