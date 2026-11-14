package readyplayer2.minecraft.ability;

import com.google.gson.JsonElement;
import com.google.gson.JsonObject;
import java.util.ArrayList;
import java.util.List;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.entity.LivingEntity;

/**
 * A game-neutral ability built from the effect vocabulary (master design 4.3). An ability has one
 * or more words: holding the key longer reaches later words, like Skyrim shouts.
 *
 * It comes either from a bundled JSON file (placeholders) or from a sampled Skyrim shout via
 * {@link readyplayer2.minecraft.sampling.SkyrimShoutTranslator}. The format moves to protocol/
 * once a second game reads it.
 */
public record AbilityDefinition(String id, String displayName, List<Word> words) {

	/** One stage of the ability. Charge seconds is how long the key must be held to reach it. */
	public record Word(String name, double chargeSeconds, double cooldownSeconds, Target target,
			List<String> sounds, List<Effect> effects) {}

	/** Which things a word affects. Only "cone" (in front of the user) exists so far. */
	public record Target(String shape, double range, double angleDegrees) {}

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

	/** Hurts the target. Amount is in the host world's health units (Minecraft: 2 = one heart). */
	public record Damage(float amount, Requirement requirement) implements Effect {}

	/** Pushes the target away from the user. Lift adds upward motion. */
	public record Knockback(double strength, double lift, Requirement requirement) implements Effect {}

	/** Reads the bundled JSON format (see content/abilities/). */
	public static AbilityDefinition parse(JsonObject json) {
		List<Word> words = new ArrayList<>();
		for (JsonElement w : json.getAsJsonArray("words")) {
			JsonObject word = w.getAsJsonObject();
			JsonObject t = word.getAsJsonObject("target");
			Target target = new Target(t.get("shape").getAsString(), t.get("range").getAsDouble(), t.get("angle_degrees").getAsDouble());
			if (!target.shape().equals("cone")) throw new IllegalArgumentException("Unsupported target shape: " + target.shape());

			List<String> sounds = new ArrayList<>();
			for (JsonElement s : word.getAsJsonArray("sounds")) sounds.add(s.getAsString());

			List<Effect> effects = new ArrayList<>();
			for (JsonElement element : word.getAsJsonArray("effects")) {
				JsonObject e = element.getAsJsonObject();
				String type = e.get("type").getAsString();
				effects.add(switch (type) {
					case "damage" -> new Damage(e.get("amount").getAsFloat(), Requirement.ALWAYS);
					case "knockback" -> new Knockback(e.get("strength").getAsDouble(),
							e.has("lift") ? e.get("lift").getAsDouble() : 0, Requirement.ALWAYS);
					default -> throw new IllegalArgumentException("Effect '" + type + "' is not supported by the Minecraft adapter yet");
				});
			}
			words.add(new Word(word.get("name").getAsString(), word.get("charge_seconds").getAsDouble(),
					word.get("cooldown_seconds").getAsDouble(), target, List.copyOf(sounds), List.copyOf(effects)));
		}
		return new AbilityDefinition(json.get("id").getAsString(), json.get("display_name").getAsString(), List.copyOf(words));
	}
}
