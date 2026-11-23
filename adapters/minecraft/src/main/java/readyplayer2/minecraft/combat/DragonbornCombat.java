package readyplayer2.minecraft.combat;

import io.netty.buffer.ByteBuf;
import net.fabricmc.fabric.api.networking.v1.PayloadTypeRegistry;
import net.fabricmc.fabric.api.networking.v1.ServerPlayNetworking;
import net.minecraft.core.registries.Registries;
import net.minecraft.network.codec.ByteBufCodecs;
import net.minecraft.network.codec.StreamCodec;
import net.minecraft.network.protocol.common.custom.CustomPacketPayload;
import net.minecraft.resources.ResourceKey;
import net.minecraft.tags.DamageTypeTags;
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

	/** Step 6d-3: what hurt or killed him; as adapters/skyrim/src/AvatarLink.h (DragonHurtKind) and AvatarProto.HURT_BY_*. */
	public static final int BY_MELEE = 0, BY_PROJECTILE = 1, BY_EXPLOSION = 2, BY_FIRE = 3, BY_MAGIC = 4, BY_OTHER = 5, BY_FALL = 6;

	/** Server to client (step 6d-3): something here hurt this visiting Dragonborn; his own Skyrim lands it (attacker -1: none). */
	public record Hurt(int attackerId, int kind, float damage) implements CustomPacketPayload {
		public static final Type<Hurt> TYPE = new Type<>(ReadyPlayer2.id("dragonborn_hurt"));
		public static final StreamCodec<ByteBuf, Hurt> CODEC = StreamCodec.composite(
				ByteBufCodecs.VAR_INT, Hurt::attackerId,
				ByteBufCodecs.VAR_INT, Hurt::kind,
				ByteBufCodecs.FLOAT, Hurt::damage,
				Hurt::new);

		@Override
		public Type<? extends CustomPacketPayload> type() {
			return TYPE;
		}
	}

	/** Client to server (step 6d-3): his Skyrim health ran out; he dies here the normal Minecraft way (killer -1: none). */
	public record Died(int cause, int killerId) implements CustomPacketPayload {
		public static final Type<Died> TYPE = new Type<>(ReadyPlayer2.id("dragonborn_died"));
		public static final StreamCodec<ByteBuf, Died> CODEC = StreamCodec.composite(
				ByteBufCodecs.VAR_INT, Died::cause,
				ByteBufCodecs.VAR_INT, Died::killerId,
				Died::new);

		@Override
		public Type<? extends CustomPacketPayload> type() {
			return TYPE;
		}
	}

	/** The player being killed by {@link #die}: his damage is not handed to Skyrim (server thread only). */
	private static ServerPlayer killing;

	public static void init() {
		PayloadTypeRegistry.serverboundPlay().register(Hit.TYPE, Hit.CODEC);
		ServerPlayNetworking.registerGlobalReceiver(Hit.TYPE, (hit, context) -> hurtMob(context.player(), hit));
		PayloadTypeRegistry.clientboundPlay().register(Hurt.TYPE, Hurt.CODEC);
		PayloadTypeRegistry.serverboundPlay().register(Died.TYPE, Died.CODEC);
		ServerPlayNetworking.registerGlobalReceiver(Died.TYPE, (died, context) -> die(context.player(), died));
	}

	/**
	 * Step 6d-3 (plan: docs/research/dragonborn-combat-in-minecraft.md, step 3), from {@code PlayerHurtMixin}: Minecraft has
	 * decided a hit on a visiting Dragonborn (its mobs' attacks, its hurt cooldown, its difficulty, a held shield), and is about to
	 * take it off his Minecraft health with Minecraft's armour. Instead it goes to his own Skyrim, whose hit code decides what it
	 * does to him (his Skyrim armour, blocking, perks, stagger); his health is Skyrim's. True: Minecraft's own damage is skipped.
	 * Fall, suffocation, drowning and hunger are left to Skyrim's own physics, breath and needs (fall damage: DECIDED, owner,
	 * November 19, 2026; the rest PROPOSED), so they are dropped here.
	 */
	public static boolean handOver(ServerPlayer player, DamageSource source, float damage) {
		if (player == killing || !DragonbornGuest.isVisiting(player.getUUID())) return false;
		if (source.is(DamageTypes.FALL) || source.is(DamageTypes.IN_WALL) || source.is(DamageTypes.CRAMMING) || source.is(DamageTypes.DROWN)
			|| source.is(DamageTypes.STARVE) || source.is(DamageTypes.FLY_INTO_WALL) || source.is(DamageTypes.DRY_OUT)) return true;
		int kind;
		if (source.is(DamageTypeTags.IS_EXPLOSION)) kind = BY_EXPLOSION;
		else if (source.is(DamageTypeTags.IS_PROJECTILE)) kind = BY_PROJECTILE;
		else if (source.is(DamageTypeTags.IS_FIRE)) kind = BY_FIRE;
		else if (source.is(DamageTypes.MAGIC) || source.is(DamageTypes.INDIRECT_MAGIC) || source.is(DamageTypes.WITHER) || source.is(DamageTypes.DRAGON_BREATH)) kind = BY_MAGIC;
		else if (source.getEntity() != null && source.getDirectEntity() == source.getEntity()) kind = BY_MELEE;
		else kind = BY_OTHER;
		Entity attacker = source.getEntity();
		int attackerId = attacker != null ? attacker.getId() : -1;
		if (ServerPlayNetworking.canSend(player, Hurt.TYPE)) ServerPlayNetworking.send(player, new Hurt(attackerId, kind, damage));
		ReadyPlayer2.LOGGER.info("Dragonborn combat: {} hurt {} for {} Minecraft damage ({}, {}): handed to his Skyrim", attacker != null ? attacker.getName().getString() : "nothing",
			player.getPlainTextName(), String.format("%.1f", damage), source.getMsgId(), byName(kind));
		return true;
	}

	/**
	 * Step 6d-3: his Skyrim health ran out. He dies the normal Minecraft way (master design 4.12 item 10, DECIDED by the owner,
	 * November 22, 2026): through Minecraft's own hurt code with a deadly hit from his killer, so a totem still saves him, the
	 * death message names the killer, the death screen shows, and he respawns at his bed or the world spawn. What he carries
	 * drops as for any Minecraft death (his Skyrim items dropping here comes later).
	 */
	private static void die(ServerPlayer player, Died died) {
		if (!DragonbornGuest.isVisiting(player.getUUID()) || !player.isAlive()) return;
		ServerLevel level = player.level();
		Entity killer = died.killerId() >= 0 ? level.getEntity(died.killerId()) : null;
		var sources = level.damageSources();
		DamageSource source = switch (died.cause()) {
			case BY_FALL -> sources.fall();
			case BY_EXPLOSION -> sources.explosion(killer, killer);
			case BY_FIRE -> sources.onFire();
			case BY_MAGIC -> sources.magic();
			default -> killer instanceof LivingEntity mob ? sources.mobAttack(mob) : sources.generic();
		};
		killing = player;
		try {
			player.hurtServer(level, source, Float.MAX_VALUE);
		} finally {
			killing = null;
		}
		ReadyPlayer2.LOGGER.info("Dragonborn combat: {}'s Skyrim health ran out ({}, killed by {}): {}", player.getPlainTextName(), byName(died.cause()),
			killer != null ? killer.getName().getString() : "nothing", player.isAlive() ? "Minecraft did not kill him (a totem, creative mode, or immune)" : "he died the Minecraft way");
	}

	private static String byName(int kind) {
		return switch (kind) {
			case BY_MELEE -> "melee";
			case BY_PROJECTILE -> "projectile";
			case BY_EXPLOSION -> "explosion";
			case BY_FIRE -> "fire";
			case BY_MAGIC -> "magic";
			case BY_FALL -> "fall";
			default -> "other";
		};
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
