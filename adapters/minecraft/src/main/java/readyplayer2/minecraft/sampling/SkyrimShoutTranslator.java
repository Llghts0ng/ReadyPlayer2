package readyplayer2.minecraft.sampling;

import com.google.gson.JsonElement;
import com.google.gson.JsonObject;
import java.util.ArrayList;
import java.util.HashSet;
import java.util.List;
import java.util.Set;
import java.util.function.ToDoubleBiFunction;
import net.minecraft.core.registries.BuiltInRegistries;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.entity.player.Player;
import readyplayer2.minecraft.ReadyPlayer2;
import readyplayer2.minecraft.ability.AbilityDefinition;
import readyplayer2.minecraft.ability.AbilityDefinition.Requirement;

/**
 * Generic translator from a sampled Skyrim shout (written by the importer) to an
 * {@link AbilityDefinition}. Nothing here is specific to one shout: every number comes from the
 * sampled data, scaled by the translation table in content/translation/skyrim.json.
 */
public final class SkyrimShoutTranslator {
	private final JsonObject table;
	private final JsonObject settings;

	public SkyrimShoutTranslator(JsonObject table, JsonObject shoutSettings) {
		this.table = table;
		this.settings = shoutSettings;
	}

	/** @param voiceType the avatar's Skyrim voice type, for example "MaleEvenToned" */
	public AbilityDefinition translate(JsonObject shout, String voiceType) {
		List<AbilityDefinition.Word> words = new ArrayList<>();
		var chargeSettings = table.getAsJsonArray("word_charge_settings");
		int index = 0;
		for (JsonElement w : shout.getAsJsonArray("words")) {
			JsonObject word = w.getAsJsonObject();
			double charge = 0;
			if (index < chargeSettings.size() && !chargeSettings.get(index).isJsonNull()) {
				String setting = chargeSettings.get(index).getAsString();
				if (settings.has(setting)) charge = settings.get(setting).getAsDouble();
			}
			words.add(translateWord(word, charge));
			index++;
		}
		return new AbilityDefinition(shout.get("editor_id").getAsString(), shout.get("name").getAsString(), List.copyOf(words),
				voice(shout.getAsJsonObject("voice"), voiceType));
	}

	private AbilityDefinition.Word translateWord(JsonObject word, double chargeSeconds) {
		var effectsJson = word.getAsJsonArray("effects");

		// Skyrim delivers a spell with one projectile: use the first effect that has one.
		JsonObject delivery = null;
		JsonObject deliveryEffect = null;
		for (JsonElement e : effectsJson) {
			JsonObject effect = e.getAsJsonObject();
			if (effect.has("projectile") && effect.get("projectile").isJsonObject()) {
				delivery = effect.getAsJsonObject("projectile");
				deliveryEffect = effect;
				break;
			}
		}
		double unitsPerMeter = table.get("units_per_meter").getAsDouble();
		double range = 8;
		double angle = 60;
		List<String> sounds = new ArrayList<>();
		if (delivery != null) {
			range = Math.min(table.get("max_range_m").getAsDouble(), delivery.get("range").getAsDouble() / unitsPerMeter);
			double spread = delivery.get("cone_spread").getAsDouble();
			angle = table.get("cone_spread_is_half_angle").getAsBoolean() ? spread * 2 : spread;
			addSound(sounds, delivery.get("sound"));
			addSound(sounds, deliveryEffect.getAsJsonObject("sounds").get("Release"));
		}

		List<AbilityDefinition.Effect> effects = new ArrayList<>();
		JsonObject archetypes = table.getAsJsonObject("archetypes");
		for (JsonElement e : effectsJson) {
			JsonObject effect = e.getAsJsonObject();
			String archetype = effect.get("archetype").getAsString();
			String key = archetypes.has(archetype) ? archetype : archetype + ":" + effect.get("actor_value").getAsString();
			if (!archetypes.has(key)) {
				ReadyPlayer2.LOGGER.info("Skipping Skyrim effect {} ({}): no Minecraft translation yet", effect.get("editor_id"), key);
				continue;
			}
			JsonObject rule = archetypes.getAsJsonObject(key);
			double magnitude = effect.get("magnitude").getAsDouble();
			Requirement requirement = both(conditions(effect.getAsJsonArray("conditions")), conditions(effect.getAsJsonArray("effect_conditions")));
			effects.add(switch (rule.get("effect").getAsString()) {
				case "knockback" -> new AbilityDefinition.Knockback(magnitude * rule.get("speed_mps_per_magnitude").getAsDouble(),
						magnitude * rule.get("lift_mps_per_magnitude").getAsDouble(), requirement);
				case "damage" -> new AbilityDefinition.Damage(magnitude / table.get("standard_health").getAsDouble(), requirement);
				default -> throw new IllegalArgumentException("Unknown effect in translation table: " + rule.get("effect"));
			});
		}
		String name = word.has("translation") && !word.get("translation").isJsonNull()
				? word.get("translation").getAsString() : word.get("editor_id").getAsString();
		return new AbilityDefinition.Word(name, chargeSeconds, word.get("recovery_seconds").getAsDouble(),
				new AbilityDefinition.Target("cone", range, angle), List.copyOf(sounds), List.copyOf(effects));
	}

	/**
	 * Skyrim's shout voice phases: start short (one word), start long (holding past the first word),
	 * end short (released on word 2), and end long (released on word 3).
	 */
	private static AbilityDefinition.Voice voice(JsonObject voice, String voiceType) {
		if (voice == null) return AbilityDefinition.Voice.NONE;
		java.util.Map<Integer, String> release = new java.util.HashMap<>();
		String endShort = line(voice, "VoicePowerEndShort", voiceType);
		String endLong = line(voice, "VoicePowerEndLong", voiceType);
		if (endShort != null) release.put(2, endShort);
		if (endLong != null) release.put(3, endLong);
		return new AbilityDefinition.Voice(line(voice, "VoicePowerStartShort", voiceType),
				line(voice, "VoicePowerStartLong", voiceType), java.util.Map.copyOf(release));
	}

	private static String line(JsonObject voice, String phase, String voiceType) {
		if (!voice.has(phase)) return null;
		JsonElement id = voice.getAsJsonObject(phase).get(voiceType);
		return id == null || id.isJsonNull() ? null : id.getAsString();
	}

	private static void addSound(List<String> sounds, JsonElement id) {
		if (id != null && !id.isJsonNull()) sounds.add(id.getAsString());
	}

	private static Requirement both(Requirement a, Requirement b) {
		return (user, target) -> a.test(user, target) && b.test(user, target);
	}

	/**
	 * Skyrim condition lists: each condition compares a function's result with a value. A condition
	 * marked OR is combined with the next one; the resulting groups are combined with AND.
	 */
	private Requirement conditions(com.google.gson.JsonArray list) {
		if (list == null || list.isEmpty()) return Requirement.ALWAYS;
		List<List<Requirement>> groups = new ArrayList<>();
		List<Requirement> current = new ArrayList<>();
		for (JsonElement element : list) {
			JsonObject c = element.getAsJsonObject();
			current.add(condition(c));
			if (!c.get("or").getAsBoolean()) {
				groups.add(current);
				current = new ArrayList<>();
			}
		}
		if (!current.isEmpty()) groups.add(current);
		return (user, target) -> groups.stream().allMatch(g -> g.stream().anyMatch(r -> r.test(user, target)));
	}

	/** One condition. Functions we cannot evaluate in Minecraft make the condition fail. */
	private Requirement condition(JsonObject c) {
		String function = c.get("function").getAsString();
		JsonObject p = c.getAsJsonObject("parameters");
		// In spell effect conditions, "Subject" is the affected actor and "Target" is the caster (UNVERIFIED).
		String runOn = c.get("run_on").getAsString();
		boolean onTarget = runOn.equals("Subject");
		if (!onTarget && !runOn.equals("Target")) return unsupported(function + " on " + runOn);

		ToDoubleBiFunction<ServerPlayer, LivingEntity> value;
		switch (function) {
			case "HasKeyword" -> {
				Set<String> entities = keywordEntities(p.get("Keyword"));
				value = (user, target) -> {
					LivingEntity subject = onTarget ? target : user;
					return entities.contains(BuiltInRegistries.ENTITY_TYPE.getKey(subject.getType()).toString()) ? 1 : 0;
				};
			}
			case "GetIsID" -> {
				String object = p.get("Object").isJsonNull() ? "" : p.get("Object").getAsString();
				if (!object.equals("Player")) return unsupported("GetIsID " + object);
				value = (user, target) -> (onTarget ? target : user) instanceof Player ? 1 : 0;
			}
			case "GetGlobalValue" -> {
				if (!p.has("GlobalValue") || p.get("GlobalValue").isJsonNull()) return unsupported("GetGlobalValue without a value");
				double global = p.get("GlobalValue").getAsDouble();
				value = (user, target) -> global;
			}
			default -> {
				return unsupported(function);
			}
		}
		double compareTo = c.get("value").isJsonNull() ? 0 : c.get("value").getAsDouble();
		String operator = c.get("operator").getAsString();
		return (user, target) -> compare(value.applyAsDouble(user, target), operator, compareTo);
	}

	private Set<String> keywordEntities(JsonElement keyword) {
		Set<String> result = new HashSet<>();
		JsonObject keywords = table.getAsJsonObject("keywords");
		if (keyword != null && !keyword.isJsonNull() && keywords.has(keyword.getAsString())) {
			for (JsonElement id : keywords.getAsJsonArray(keyword.getAsString())) result.add(id.getAsString());
		}
		return result;
	}

	private static Requirement unsupported(String what) {
		ReadyPlayer2.LOGGER.info("Skyrim condition '{}' cannot be evaluated in Minecraft yet; treating it as false", what);
		return (user, target) -> false;
	}

	private static boolean compare(double a, String operator, double b) {
		return switch (operator) {
			case "EqualTo" -> a == b;
			case "NotEqualTo" -> a != b;
			case "GreaterThan" -> a > b;
			case "GreaterThanOrEqualTo" -> a >= b;
			case "LessThan" -> a < b;
			case "LessThanOrEqualTo" -> a <= b;
			default -> false;
		};
	}
}
