package readyplayer2.minecraft.sampling;

import com.google.gson.JsonObject;
import com.google.gson.JsonParser;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Optional;
import net.fabricmc.loader.api.FabricLoader;
import readyplayer2.minecraft.ReadyPlayer2;

/**
 * Finds the private cache of sampled game files (master design 4.10). The importer fills it from
 * the player's own installs; the mod only reads it.
 */
public final class SampleCache {
	private SampleCache() {}

	/** The cache folder: the "readyplayer2.cache" setting, or a folder next to the game's own files. */
	public static Path root() {
		String configured = System.getProperty("readyplayer2.cache");
		if (configured != null && !configured.isBlank()) return Path.of(configured);
		return FabricLoader.getInstance().getGameDir().resolve("readyplayer2-cache");
	}

	public static Path resourcePack() {
		return root().resolve("minecraft").resolve("resourcepack");
	}

	/** Reads a JSON file from the cache, for example "skyrim/shouts/unrelentingforceshout". */
	public static Optional<JsonObject> read(String name) {
		Path file = root().resolve(name + ".json");
		if (!Files.isRegularFile(file)) return Optional.empty();
		try {
			return Optional.of(JsonParser.parseString(Files.readString(file)).getAsJsonObject());
		} catch (IOException | RuntimeException e) {
			ReadyPlayer2.LOGGER.warn("Could not read sampled file {}", file, e);
			return Optional.empty();
		}
	}

	/** Reads a JSON file bundled inside the mod (copied from the repository's content/ folder). */
	public static JsonObject bundled(String path) {
		try (InputStream in = SampleCache.class.getResourceAsStream("/readyplayer2/" + path + ".json")) {
			if (in == null) throw new IllegalStateException("Missing bundled file " + path);
			return JsonParser.parseReader(new InputStreamReader(in, StandardCharsets.UTF_8)).getAsJsonObject();
		} catch (IOException e) {
			throw new IllegalStateException("Could not read bundled file " + path, e);
		}
	}
}
