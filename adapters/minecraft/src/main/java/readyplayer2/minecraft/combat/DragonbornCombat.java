package readyplayer2.minecraft.combat;

import io.netty.buffer.ByteBuf;
import net.fabricmc.fabric.api.networking.v1.PayloadTypeRegistry;
import net.fabricmc.fabric.api.networking.v1.ServerPlayNetworking;
import net.minecraft.core.registries.Registries;
import net.minecraft.network.codec.ByteBufCodecs;
import net.minecraft.network.codec.StreamCodec;
import net.minecraft.network.protocol.common.custom.CustomPacketPayload;
import net.minecraft.resources.ResourceKey;
import net.minecraft.server.level.ServerLevel;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.damagesource.DamageSource;
import net.minecraft.world.damagesource.DamageType;
import net.minecraft.world.damagesource.DamageTypes;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.entity.player.Player;
import readyplayer2.minecraft.ReadyPlayer2;
import readyplayer2.minecraft.visit.DragonbornGuest;

/**
 * Step 6d-2 (plan: docs/research/dragonborn-combat-in-minecraft.md, DECIDED by the owner, November 20, 2026): the visiting
 * Dragonborn's hits on Minecraft mobs. Skyrim decides the hit (his reach, timing, perks, sneak and power attacks, arrows,
 * Skyrim's difficulty: adapters/skyrim/src/McMobs.cpp measures what its combat took off the mob's stand-in); this class
 * decides what the hit does, the Minecraft way: the mob is hurt by the player (hurt flash, knockback, armour, death, drops,
 * experience and kill credit), with Minecraft's own hurt cooldown.
 */
public final class DragonbornCombat {
	private DragonbornCombat() {}

	/** As in adapters/skyrim/src/AvatarLink.h (DragonHitKind, DragonHitFlag) and AvatarProto. */
	public static final int MELEE = 0, PROJECTILE = 1, MAGIC = 2, OTHER = 3;
	public static final int FLAG_POWER_ATTACK = 1, FLAG_SNEAK_ATTACK = 2, FLAG_BASH = 4;
	/** A hit farther away than this is refused (the mob table reaches 24 blocks; Skyrim's arrows fly farther). */
	private static final double MAX_DISTANCE = 64.0;

	/** Client to server: the visiting Dragonborn hit this mob for this much Skyrim damage (kind and flags as above). */
	public record Hit(int mobId, int kind, int flags, float skyrimDamage) implements CustomPacketPayload {
		public static final Type<Hit> TYPE = new Type<>(ReadyPlayer2.id("dragonborn_hit"));
		public static final StreamCodec<ByteBuf, Hit> CODEC = StreamCodec.composite(
				ByteBufCodecs.VAR_INT, Hit::mobId,
				ByteBufCodecs.VAR_INT, Hit::kind,
				ByteBufCodecs.VAR_INT, Hit::flags,
				ByteBufCodecs.FLOAT, Hit::skyrimDamage,
				Hit::new);

		@Override
		public Type<? extends CustomPacketPayload> type() {
			return TYPE;
		}
	}

	public static void init() {
		PayloadTypeRegistry.serverboundPlay().register(Hit.TYPE, Hit.CODEC);
		ServerPlayNetworking.registerGlobalReceiver(Hit.TYPE, (hit, context) -> hurtMob(context.player(), hit));
	}

	private static void hurtMob(ServerPlayer player, Hit hit) {
		if (!DragonbornGuest.isVisiting(player.getUUID()) || !player.isAlive() || !(hit.skyrimDamage() > 0.0F)) return;
		ServerLevel level = player.level();
		Entity entity = level.getEntity(hit.mobId());
		if (!(entity instanceof LivingEntity mob) || entity instanceof Player || !mob.isAlive() || mob.distanceToSqr(player) > MAX_DISTANCE * MAX_DISTANCE) {
			ReadyPlayer2.LOGGER.info("Dragonborn combat: hit on mob {} refused (gone, dead, a player, or too far)", hit.mobId());
			return;
		}
		// Minecraft's own damage types, with him as the attacker: kill credit, drops and experience work as for a player's hit.
		// Arrows and spells have no Minecraft entity of their own (they flew in Skyrim), so he is also the direct source.
		ResourceKey<DamageType> type = switch (hit.kind()) {
			case PROJECTILE -> DamageTypes.ARROW;
			case MAGIC -> DamageTypes.INDIRECT_MAGIC;
			default -> DamageTypes.PLAYER_ATTACK;
		};
		DamageSource source = new DamageSource(level.registryAccess().lookupOrThrow(Registries.DAMAGE_TYPE).getOrThrow(type), player, player);
		float damage = Math.min(hit.skyrimDamage() / SkyrimCombat.SKYRIM_PER_MINECRAFT_DAMAGE, 10000.0F);
		float before = mob.getHealth();
		boolean hurt = mob.hurtServer(level, source, damage);
		if (hurt && mob.isAlive() && (hit.flags() & FLAG_POWER_ATTACK) != 0) {
			// A power attack shoves harder, like a sprint hit in Minecraft (Player.attack: knockback 0.5 on top of the hit's own).
			mob.knockback(0.5, player.getX() - mob.getX(), player.getZ() - mob.getZ(), source, damage);
		}
		if (hurt) player.setLastHurtMob(mob);
		ReadyPlayer2.LOGGER.info("Dragonborn combat: {} hit {} for {} Skyrim damage = {} Minecraft ({}{}{}): health {} -> {}{}", player.getPlainTextName(),
			mob.getName().getString(), String.format("%.1f", hit.skyrimDamage()), String.format("%.1f", damage), kindName(hit.kind()),
			(hit.flags() & FLAG_POWER_ATTACK) != 0 ? ", power attack" : "", (hit.flags() & FLAG_SNEAK_ATTACK) != 0 ? ", sneak attack" : "",
			String.format("%.1f", before), String.format("%.1f", mob.getHealth()), hurt ? (mob.isAlive() ? "" : ", killed")
				: " (not hurt: still in its hurt cooldown, or immune)");
	}

	private static String kindName(int kind) {
		return switch (kind) {
			case MELEE -> "melee";
			case PROJECTILE -> "arrow";
			case MAGIC -> "magic";
			default -> "other";
		};
	}
}
