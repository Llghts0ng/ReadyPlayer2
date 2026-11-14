package readyplayer2.minecraft.ability;

import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.UUID;
import net.minecraft.core.particles.ParticleTypes;
import net.minecraft.network.chat.Component;
import net.minecraft.server.level.ServerLevel;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.sounds.SoundEvents;
import net.minecraft.sounds.SoundSource;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.phys.AABB;
import net.minecraft.world.phys.Vec3;

/**
 * Turns an {@link AbilityDefinition} into Minecraft behavior. Runs on the server only.
 * The look (particles, sound) is chosen here, by the adapter, from Minecraft's own built-in effects.
 */
public class AbilityExecutor {
	private final AbilityDefinition ability;
	private final Map<UUID, Long> readyAtTick = new HashMap<>();

	public AbilityExecutor(AbilityDefinition ability) {
		this.ability = ability;
	}

	public void tryUse(ServerPlayer player) {
		if (player.isSpectator() || !player.isAlive()) return;
		ServerLevel level = player.level();
		long now = level.getGameTime();
		long readyAt = readyAtTick.getOrDefault(player.getUUID(), 0L);
		if (now < readyAt) {
			long seconds = (readyAt - now + 19) / 20;
			player.sendOverlayMessage(Component.literal(ability.displayName() + " ready in " + seconds + "s"));
			return;
		}
		readyAtTick.put(player.getUUID(), now + ability.cooldownSeconds() * 20L);

		Vec3 eye = player.getEyePosition();
		Vec3 look = player.getLookAngle();
		for (LivingEntity target : findTargets(player, level, eye, look)) {
			for (AbilityDefinition.Effect effect : ability.effects()) apply(effect, player, level, target, eye);
		}
		present(level, eye, look);
	}

	private List<LivingEntity> findTargets(ServerPlayer player, ServerLevel level, Vec3 eye, Vec3 look) {
		double range = ability.target().range();
		double minDot = Math.cos(Math.toRadians(ability.target().angleDegrees() / 2));
		AABB box = new AABB(eye, eye).inflate(range);
		return level.getEntitiesOfClass(LivingEntity.class, box, e -> {
			if (e == player || !e.isAlive() || e.isSpectator()) return false;
			Vec3 toTarget = e.getBoundingBox().getCenter().subtract(eye);
			double distance = toTarget.length();
			return distance <= range && (distance < 1.0 || toTarget.normalize().dot(look) >= minDot);
		});
	}

	private void apply(AbilityDefinition.Effect effect, ServerPlayer player, ServerLevel level, LivingEntity target, Vec3 eye) {
		switch (effect) {
			case AbilityDefinition.Damage d -> target.hurtServer(level, player.damageSources().playerAttack(player), d.amount());
			case AbilityDefinition.Knockback k -> {
				Vec3 away = new Vec3(target.getX() - eye.x, 0, target.getZ() - eye.z);
				Vec3 flat = away.lengthSqr() < 1.0e-4 ? new Vec3(player.getLookAngle().x, 0, player.getLookAngle().z) : away;
				// Closer targets fly further; the host world's physics (gravity, friction) does the rest.
				double falloff = 1.0 - 0.5 * Math.min(1.0, away.length() / ability.target().range());
				Vec3 push = flat.normalize().scale(k.strength() * falloff);
				target.push(push.x, k.lift(), push.z);
				target.needsSync = true;
			}
		}
	}

	private void present(ServerLevel level, Vec3 eye, Vec3 look) {
		level.playSound(null, eye.x, eye.y, eye.z, SoundEvents.ENDER_DRAGON_GROWL, SoundSource.PLAYERS, 0.8f, 1.6f);
		level.playSound(null, eye.x, eye.y, eye.z, SoundEvents.WIND_CHARGE_BURST, SoundSource.PLAYERS, 1.0f, 0.8f);
		for (double d = 1.5; d <= ability.target().range(); d += 1.5) {
			Vec3 p = eye.add(look.scale(d));
			double spread = d * 0.25;
			level.sendParticles(ParticleTypes.GUST, p.x, p.y, p.z, 1, spread, spread, spread, 0);
			level.sendParticles(ParticleTypes.CLOUD, p.x, p.y, p.z, 4, spread, spread, spread, 0.02);
		}
	}
}
