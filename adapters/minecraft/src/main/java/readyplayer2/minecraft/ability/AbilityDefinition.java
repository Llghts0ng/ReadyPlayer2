package readyplayer2.minecraft.ability;

import com.google.gson.JsonElement;
import com.google.gson.JsonObject;
import com.google.gson.JsonParser;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;

/**
 * A game-neutral description of an ability, read from JSON (master design 4.3). It uses only the
 * shared effect vocabulary; each game's adapter decides how those effects look and feel.
 *
 * Prototype note: this lives in the Minecraft adapter for now. Once the shared protocol exists,
 * the format moves to protocol/ so the Skyrim adapter can read the same files.
 */
public record AbilityDefinition(String id, String displayName, int cooldownSeconds, Target target, List<Effect> effects) {

	/** Which things an ability affects. Only "cone" (in front of the user) exists so far. */
	public record Target(String shape, double range, double angleDegrees) {}

	/** One entry from the effect vocabulary. */
	public sealed interface Effect permits Damage, Knockback {}

	/** Hurts each target. Amount is in the host world's own health units (Minecraft: 2 = one heart). */
	public record Damage(float amount) implements Effect {}

	/** Pushes each target away from the user. Lift adds upward motion. */
	public record Knockback(double strength, double lift) implements Effect {}

	public static AbilityDefinition loadBundled(String name) {
		String path = "/readyplayer2/abilities/" + name + ".json";
		try (InputStream in = AbilityDefinition.class.getResourceAsStream(path)) {
			if (in == null) throw new IllegalStateException("Missing ability file " + path);
			return parse(JsonParser.parseReader(new InputStreamReader(in, StandardCharsets.UTF_8)).getAsJsonObject());
		} catch (IOException e) {
			throw new IllegalStateException("Could not read " + path, e);
		}
	}

	public static AbilityDefinition parse(JsonObject json) {
		JsonObject t = json.getAsJsonObject("target");
		Target target = new Target(t.get("shape").getAsString(), t.get("range").getAsDouble(), t.get("angle_degrees").getAsDouble());
		if (!target.shape().equals("cone")) throw new IllegalArgumentException("Unsupported target shape: " + target.shape());

		List<Effect> effects = new ArrayList<>();
		for (JsonElement element : json.getAsJsonArray("effects")) {
			JsonObject e = element.getAsJsonObject();
			String type = e.get("type").getAsString();
			effects.add(switch (type) {
				case "damage" -> new Damage(e.get("amount").getAsFloat());
				case "knockback" -> new Knockback(e.get("strength").getAsDouble(), e.has("lift") ? e.get("lift").getAsDouble() : 0);
				default -> throw new IllegalArgumentException("Effect '" + type + "' is not supported by the Minecraft adapter yet");
			});
		}
		return new AbilityDefinition(json.get("id").getAsString(), json.get("display_name").getAsString(),
				json.get("cooldown_seconds").getAsInt(), target, List.copyOf(effects));
	}
}
