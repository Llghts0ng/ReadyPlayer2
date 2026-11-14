package readyplayer2.minecraft.ability;

import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.UUID;
import net.minecraft.core.Holder;
import net.minecraft.core.particles.ParticleTypes;
import net.minecraft.network.chat.Component;
import net.minecraft.resources.Identifier;
import net.minecraft.server.MinecraftServer;
import net.minecraft.server.level.ServerLevel;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.sounds.SoundEvent;
import net.minecraft.sounds.SoundSource;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.phys.AABB;
import net.minecraft.world.phys.Vec3;

/**
 * Runs an {@link AbilityDefinition} on the server. The player holds the key to charge through the
 * words; the shout fires on release, or by itself once the last word is reached. Timing, hits,
 * cooldowns, and the voice are all decided here, so every player sees and hears the same result.
 */
public class AbilityExecutor {
	/** A standard Minecraft player's full health (10 hearts); damage shares are taken of this. */
	private static final float STANDARD_HEALTH = 20f;
	/** Minecraft speeds are blocks per tick; the protocol uses meters per second. */
	private static final double TICKS_PER_SECOND = 20.0;

	/** One shout being charged. targetWords is 0 while the key is held, or a fixed count for /rp2 shout. */
	private static final class Charge {
		final long startTick;
		final int targetWords;
		boolean chargeVoicePlayed;

		Charge(long startTick, int targetWords) {
			this.startTick = startTick;
			this.targetWords = targetWords;
		}
	}

	private final AbilityDefinition ability;
	private final Map<UUID, Long> readyAtTick = new HashMap<>();
	private final Map<UUID, Charge> charging = new HashMap<>();

	public AbilityExecutor(AbilityDefinition ability) {
		this.ability = ability;
	}

	public AbilityDefinition ability() {
		return ability;
	}

	/** The shout key went down. */
	public void startCharging(ServerPlayer player) {
		if (!canUse(player, true)) return;
		charging.put(player.getUUID(), new Charge(player.level().getGameTime(), 0));
	}

	/** The shout key came up. */
	public void release(ServerPlayer player) {
		Charge charge = charging.get(player.getUUID());
		if (charge == null || charge.targetWords != 0) return;
		charging.remove(player.getUUID());
		fire(player, wordsReached(heldSeconds(player, charge)), charge);
	}

	/** Shouts the given number of words as if the key were held that long (the /rp2 shout command). */
	public void shoutWords(ServerPlayer player, int words) {
		if (!canUse(player, true)) return;
		int target = Math.max(1, Math.min(words, ability.words().size()));
		charging.put(player.getUUID(), new Charge(player.level().getGameTime(), target));
	}

	/** Called every server tick: plays the charging voice and fires shouts that are fully charged. */
	public void tick(MinecraftServer server) {
		if (charging.isEmpty()) return;
		charging.entrySet().removeIf(entry -> {
			ServerPlayer player = server.getPlayerList().getPlayer(entry.getKey());
			if (player == null) return true;
			Charge charge = entry.getValue();
			double held = heldSeconds(player, charge);
			int maxWords = charge.targetWords != 0 ? charge.targetWords : ability.words().size();

			// Past the first word, Skyrim starts the drawn-out first word ("FUS...").
			if (!charge.chargeVoicePlayed && maxWords > 1 && held >= ability.words().get(1).chargeSeconds()) {
				playVoice(player, ability.voice().charge());
				charge.chargeVoicePlayed = true;
			}
			if (held < ability.words().get(maxWords - 1).chargeSeconds()) return false;
			fire(player, maxWords, charge);
			return true;
		});
	}

	public void resetCooldown(ServerPlayer player) {
		readyAtTick.remove(player.getUUID());
	}

	private static double heldSeconds(ServerPlayer player, Charge charge) {
		return (player.level().getGameTime() - charge.startTick) / TICKS_PER_SECOND;
	}

	private int wordsReached(double heldSeconds) {
		int reached = 1;
		for (int i = 1; i < ability.words().size(); i++) {
			if (heldSeconds >= ability.words().get(i).chargeSeconds()) reached = i + 1;
		}
		return reached;
	}

	private boolean canUse(ServerPlayer player, boolean tellPlayer) {
		if (player.isSpectator() || !player.isAlive()) return false;
		long now = player.level().getGameTime();
		long readyAt = readyAtTick.getOrDefault(player.getUUID(), 0L);
		if (now >= readyAt) return true;
		if (tellPlayer) {
			long seconds = (readyAt - now + 19) / 20;
			player.sendOverlayMessage(Component.literal(ability.displayName() + " ready in " + seconds + "s"));
		}
		return false;
	}

	private void fire(ServerPlayer player, int wordCount, Charge charge) {
		if (!canUse(player, false)) return;
		AbilityDefinition.Word word = ability.words().get(wordCount - 1);
		ServerLevel level = player.level();
		readyAtTick.put(player.getUUID(), level.getGameTime() + Math.round(word.cooldownSeconds() * TICKS_PER_SECOND));

		// The spoken shout: one line for a single word, otherwise the charge line plus the ending.
		if (wordCount == 1) {
			playVoice(player, ability.voice().tap());
		} else {
			if (!charge.chargeVoicePlayed) playVoice(player, ability.voice().charge());
			playVoice(player, ability.voice().release().get(wordCount));
		}

		Vec3 eye = player.getEyePosition();
		Vec3 look = player.getLookAngle();
		for (LivingEntity target : findTargets(player, level, eye, look, word.target())) {
			for (AbilityDefinition.Effect effect : word.effects()) {
				if (effect.requirement().test(player, target)) apply(effect, player, level, target, eye, word.target());
			}
		}
		present(level, eye, look, word);
		StringBuilder spoken = new StringBuilder();
		for (int i = 0; i < wordCount; i++) spoken.append(i == 0 ? "" : " ").append(ability.words().get(i).name());
		player.sendOverlayMessage(Component.literal(spoken.toString()));
	}

	private List<LivingEntity> findTargets(ServerPlayer player, ServerLevel level, Vec3 eye, Vec3 look, AbilityDefinition.Target target) {
		double range = target.rangeMeters();
		double minDot = Math.cos(Math.toRadians(target.angleDegrees() / 2));
		AABB box = new AABB(eye, eye).inflate(range);
		return level.getEntitiesOfClass(LivingEntity.class, box, e -> {
			if (e == player || !e.isAlive() || e.isSpectator()) return false;
			Vec3 toTarget = e.getBoundingBox().getCenter().subtract(eye);
			double distance = toTarget.length();
			// Very close targets are always hit, so a narrow cone still catches someone standing next to you.
			boolean inCone = distance <= range && (distance < 1.5 || toTarget.normalize().dot(look) >= minDot);
			// Shouts do not go through walls: the user must be able to see the target.
			return inCone && player.hasLineOfSight(e);
		});
	}

	private void apply(AbilityDefinition.Effect effect, ServerPlayer player, ServerLevel level, LivingEntity target, Vec3 eye,
			AbilityDefinition.Target area) {
		switch (effect) {
			case AbilityDefinition.Damage d ->
					target.hurtServer(level, player.damageSources().playerAttack(player), (float) (d.share() * STANDARD_HEALTH));
			case AbilityDefinition.Knockback k -> {
				Vec3 away = new Vec3(target.getX() - eye.x, 0, target.getZ() - eye.z);
				Vec3 flat = away.lengthSqr() < 1.0e-4 ? new Vec3(player.getLookAngle().x, 0, player.getLookAngle().z) : away;
				// Closer targets fly further; the host world's physics (gravity, friction) does the rest.
				double falloff = 1.0 - 0.5 * Math.min(1.0, away.length() / area.rangeMeters());
				Vec3 push = flat.normalize().scale(k.speedMps() / TICKS_PER_SECOND * falloff);
				target.push(push.x, k.liftMps() / TICKS_PER_SECOND, push.z);
				target.needsSync = true;
			}
		}
	}

	private static void playVoice(ServerPlayer player, String soundId) {
		if (soundId == null) return;
		playSound(player.level(), player.getEyePosition(), soundId);
	}

	/**
	 * A direct sound event: clients look the id up in their resource packs (for sampled sounds, the
	 * pack in their own cache), so the server needs no copy of the files.
	 */
	private static void playSound(ServerLevel level, Vec3 at, String soundId) {
		Holder<SoundEvent> sound = Holder.direct(SoundEvent.createVariableRangeEvent(Identifier.parse(soundId)));
		level.playSound(null, at.x, at.y, at.z, sound, SoundSource.PLAYERS, 2.0f, 1.0f);
	}

	private void present(ServerLevel level, Vec3 eye, Vec3 look, AbilityDefinition.Word word) {
		for (String id : word.sounds()) playSound(level, eye, id);
		// PLACEHOLDER visuals (principle 14) until prototype 5 decides between compositing and an effect player.
		double particleRange = Math.min(word.target().rangeMeters(), 16);
		for (double d = 1.5; d <= particleRange; d += 1.5) {
			Vec3 p = eye.add(look.scale(d));
			double spread = d * Math.tan(Math.toRadians(word.target().angleDegrees() / 2)) * 0.5 + 0.2;
			level.sendParticles(ParticleTypes.GUST, p.x, p.y, p.z, 1, spread, spread, spread, 0);
			level.sendParticles(ParticleTypes.CLOUD, p.x, p.y, p.z, 4, spread, spread, spread, 0.02);
		}
	}
}
