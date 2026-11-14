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
 * words; the shout fires on release, or by itself once the last word is reached. Timing, hits, and
 * cooldowns are all decided here, so every player sees the same result.
 */
public class AbilityExecutor {
	/** A standard Minecraft player's full health (10 hearts); damage shares are taken of this. */
	private static final float STANDARD_HEALTH = 20f;
	/** Minecraft speeds are blocks per tick; the protocol uses meters per second. */
	private static final double TICKS_PER_SECOND = 20.0;

	private final AbilityDefinition ability;
	private final Map<UUID, Long> readyAtTick = new HashMap<>();
	private final Map<UUID, Long> chargeStartTick = new HashMap<>();

	public AbilityExecutor(AbilityDefinition ability) {
		this.ability = ability;
	}

	public AbilityDefinition ability() {
		return ability;
	}

	/** The shout key went down. */
	public void startCharging(ServerPlayer player) {
		if (!canUse(player, true)) return;
		chargeStartTick.put(player.getUUID(), player.level().getGameTime());
	}

	/** The shout key came up. */
	public void release(ServerPlayer player) {
		Long start = chargeStartTick.remove(player.getUUID());
		if (start == null) return;
		double heldSeconds = (player.level().getGameTime() - start) / 20.0;
		fire(player, wordsReached(heldSeconds));
	}

	/** Called every server tick: fires shouts that have reached their last word. */
	public void tick(MinecraftServer server) {
		if (chargeStartTick.isEmpty()) return;
		double fullCharge = ability.words().getLast().chargeSeconds();
		chargeStartTick.entrySet().removeIf(entry -> {
			ServerPlayer player = server.getPlayerList().getPlayer(entry.getKey());
			if (player == null) return true;
			double held = (player.level().getGameTime() - entry.getValue()) / 20.0;
			if (held < fullCharge) return false;
			fire(player, ability.words().size());
			return true;
		});
	}

	/** Fires immediately with the given number of words (used by the /rp2 shout command). */
	public void fireNow(ServerPlayer player, int words) {
		if (!canUse(player, true)) return;
		fire(player, Math.max(1, Math.min(words, ability.words().size())));
	}

	public void resetCooldown(ServerPlayer player) {
		readyAtTick.remove(player.getUUID());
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

	private void fire(ServerPlayer player, int wordCount) {
		if (!canUse(player, false)) return;
		AbilityDefinition.Word word = ability.words().get(wordCount - 1);
		ServerLevel level = player.level();
		readyAtTick.put(player.getUUID(), level.getGameTime() + Math.round(word.cooldownSeconds() * 20));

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
			return distance <= range && (distance < 1.5 || toTarget.normalize().dot(look) >= minDot);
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

	private void present(ServerLevel level, Vec3 eye, Vec3 look, AbilityDefinition.Word word) {
		for (String id : word.sounds()) {
			// A direct sound event: clients look the id up in their resource packs (for sampled
			// sounds, the pack in their own cache), so the server needs no copy of the files.
			Holder<SoundEvent> sound = Holder.direct(SoundEvent.createVariableRangeEvent(Identifier.parse(id)));
			level.playSound(null, eye.x, eye.y, eye.z, sound, SoundSource.PLAYERS, 2.0f, 1.0f);
		}
		// PLACEHOLDER visuals (principle 14) until the generic NIF effect player exists.
		double particleRange = Math.min(word.target().rangeMeters(), 16);
		for (double d = 1.5; d <= particleRange; d += 1.5) {
			Vec3 p = eye.add(look.scale(d));
			double spread = d * Math.tan(Math.toRadians(word.target().angleDegrees() / 2)) * 0.5 + 0.2;
			level.sendParticles(ParticleTypes.GUST, p.x, p.y, p.z, 1, spread, spread, spread, 0);
			level.sendParticles(ParticleTypes.CLOUD, p.x, p.y, p.z, 4, spread, spread, spread, 0.02);
		}
	}
}
