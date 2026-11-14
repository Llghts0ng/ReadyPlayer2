package readyplayer2.minecraft.ability;

import com.google.gson.JsonElement;
import com.google.gson.JsonObject;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.entity.LivingEntity;

/**
 * A game-neutral ability in the common-language format (protocol/ability.md, version 0.2). An
 * ability has one or more words: holding the key longer reaches later words, like Skyrim shouts.
 * All numbers are in the protocol's neutral units (meters, seconds, share of health, meters per
 * second); {@link AbilityExecutor} converts them to Minecraft units.
 *
 * It comes either from a bundled JSON file (placeholders) or from a sampled Skyrim shout via
 * {@link readyplayer2.minecraft.sampling.SkyrimShoutTranslator}.
 */
public record AbilityDefinition(String id, String displayName, List<Word> words, Voice voice) {

	/**
	 * The avatar's spoken lines, as sound names: tap (fired on the first word), charge (holding past
	 * the first word), and release (keyed by the number of words reached, from 2). Any may be absent.
	 */
	public record Voice(String tap, String charge, Map<Integer, String> release) {
		public static final Voice NONE = new Voice(null, null, Map.of());
	}

	/** One stage of the ability. Charge seconds is how long the key must be held to reach it. */
	public record Word(String name, double chargeSeconds, double cooldownSeconds, Target target,
			List<String> sounds, List<Effect> effects) {}

	/** Which things a word affects. Only "cone" (in front of the user) exists so far. Range in meters. */
	public record Target(String shape, double rangeMeters, double angleDegrees) {}

	/** Decides, per target, whether an effect applies (for example Skyrim's effect conditions). */
	@FunctionalInterface
	public interface Requirement {
		Requirement ALWAYS = (user, target) -> true;
		boolean test(ServerPlayer user, LivingEntity target);
	}

	/** One entry from the effect vocabulary. */
	public sealed interface Effect permits Damage, Knockback {
		Requirement requirement();
	}

	/** Hurts the target by this share of a standard character's full health (0.1 = 10%). */
	public record Damage(double share, Requirement requirement) implements Effect {}

	/** Pushes the target away from the user at this speed (m/s), plus an upward speed (m/s). */
	public record Knockback(double speedMps, double liftMps, Requirement requirement) implements Effect {}

	public static final String FORMAT = "readyplayer2.ability/0.2";

	/** Reads the JSON format defined in protocol/ability.md. */
	public static AbilityDefinition parse(JsonObject json) {
		String format = json.has("format") ? json.get("format").getAsString() : "(missing)";
		if (!format.equals(FORMAT)) throw new IllegalArgumentException("Unsupported ability format " + format + "; expected " + FORMAT);
		List<Word> words = new ArrayList<>();
		for (JsonElement w : json.getAsJsonArray("words")) {
			JsonObject word = w.getAsJsonObject();
			JsonObject t = word.getAsJsonObject("target");
			Target target = new Target(t.get("shape").getAsString(), t.get("range_m").getAsDouble(), t.get("angle_degrees").getAsDouble());
			if (!target.shape().equals("cone")) throw new IllegalArgumentException("Unsupported target shape: " + target.shape());

			List<String> sounds = new ArrayList<>();
			for (JsonElement s : word.getAsJsonArray("sounds")) sounds.add(s.getAsString());

			List<Effect> effects = new ArrayList<>();
			for (JsonElement element : word.getAsJsonArray("effects")) {
				JsonObject e = element.getAsJsonObject();
				String type = e.get("type").getAsString();
				effects.add(switch (type) {
					case "damage" -> new Damage(e.get("share").getAsDouble(), Requirement.ALWAYS);
					case "knockback" -> new Knockback(e.get("speed_mps").getAsDouble(),
							e.has("lift_mps") ? e.get("lift_mps").getAsDouble() : 0, Requirement.ALWAYS);
					default -> throw new IllegalArgumentException("Effect '" + type + "' is not supported by the Minecraft adapter yet");
				});
			}
			words.add(new Word(word.get("name").getAsString(), word.get("charge_seconds").getAsDouble(),
					word.get("cooldown_seconds").getAsDouble(), target, List.copyOf(sounds), List.copyOf(effects)));
		}
		Voice voice = Voice.NONE;
		if (json.has("voice")) {
			JsonObject v = json.getAsJsonObject("voice");
			Map<Integer, String> release = new HashMap<>();
			if (v.has("release")) {
				for (var r : v.getAsJsonObject("release").entrySet()) release.put(Integer.parseInt(r.getKey()), r.getValue().getAsString());
			}
			voice = new Voice(v.has("tap") ? v.get("tap").getAsString() : null,
					v.has("charge") ? v.get("charge").getAsString() : null, Map.copyOf(release));
		}
		return new AbilityDefinition(json.get("id").getAsString(), json.get("display_name").getAsString(), List.copyOf(words), voice);
	}
}
