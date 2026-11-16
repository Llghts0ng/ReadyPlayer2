// Adapted from SkyCraft's combat/SkyCombat.java and mixin/ServerPlayerMixin.java (https://github.com/chasmlol/SkyCraft),
// Copyright (c) 2026 chasmlol, MIT License; see third_party/skycraft.md. Changes for Ready Player-2 are GPL-3.0-or-later.
package readyplayer2.minecraft.combat;

import java.util.HashMap;
import java.util.Iterator;
import java.util.List;
import java.util.Map;
import java.util.UUID;
import net.fabricmc.fabric.api.entity.event.v1.ServerLivingEntityEvents;
import net.fabricmc.fabric.api.event.lifecycle.v1.ServerTickEvents;
import net.fabricmc.fabric.api.networking.v1.PayloadTypeRegistry;
import net.fabricmc.fabric.api.networking.v1.ServerPlayConnectionEvents;
import net.fabricmc.fabric.api.networking.v1.ServerPlayNetworking;
import net.fabricmc.fabric.api.object.builder.v1.entity.FabricDefaultAttributeRegistry;
import net.minecraft.core.Registry;
import net.minecraft.core.component.DataComponents;
import net.minecraft.core.registries.BuiltInRegistries;
import net.minecraft.core.registries.Registries;
import net.minecraft.network.chat.Component;
import net.minecraft.resources.ResourceKey;
import net.minecraft.server.MinecraftServer;
import net.minecraft.server.level.ServerLevel;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.InteractionHand;
import net.minecraft.world.damagesource.DamageSource;
import net.minecraft.world.damagesource.DamageType;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.EntityType;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.entity.MobCategory;
import readyplayer2.minecraft.ReadyPlayer2;
import readyplayer2.minecraft.background.BackgroundMode;

/**
 * Step 5e-2, combat at Minecraft's pace while Steve visits Skyrim (master design 4.12). Runs on the server: the built-in
 * one in single player, or a real one.
 *
 * <p>Each visiting player's client sends the Skyrim people near them every tick; each gets an invisible
 * {@link SkyrimActorEntity} at its exact place in the away dimension. Minecraft weapons hit those like any mob; the
 * result goes back to that player's Skyrim, which lands it on the real person. Skyrim's hits on the player come back as
 * Minecraft damage from the attacker's stand-in, so armour, shields, knockback, hurt sounds and the death message all
 * work the Minecraft way.
 *
 * <p>Damage crosses as a share of a standard character's health (4.12 item 1, PROPOSED numbers): 20 in Minecraft, 100 in
 * Skyrim. When the player's health runs out while visiting, Skyrim (the visited world) decides the death (4.12 item 5):
 * Minecraft's own death (death screen, dropped items, respawn) is skipped and Skyrim returns them to where they arrived
 * (4.12 item 7, PROPOSED). A held Totem of Undying still saves them first, as in Minecraft.
 */
public final class SkyrimCombat {
	public static final ResourceKey<EntityType<?>> SKYRIM_ACTOR_KEY = ResourceKey.create(Registries.ENTITY_TYPE, ReadyPlayer2.id("skyrim_actor"));
	public static final EntityType<SkyrimActorEntity> SKYRIM_ACTOR = Registry.register(
		BuiltInRegistries.ENTITY_TYPE,
		SKYRIM_ACTOR_KEY,
		EntityType.Builder.<SkyrimActorEntity>of(SkyrimActorEntity::new, MobCategory.MISC)
			.sized(0.6F, 1.8F)
			.noSave()
			.noSummon()
			.noLootTable()
			.clientTrackingRange(10)
			.updateInterval(1)
			.build(SKYRIM_ACTOR_KEY));

	/** Skyrim damage per Minecraft damage: standard health 100 in Skyrim, 20 in Minecraft (4.12; the Skyrim side uses the same). */
	public static final float SKYRIM_PER_MINECRAFT_DAMAGE = 5.0F;
	public static final ResourceKey<DamageType> SKYRIM_MELEE = damageType("skyrim_melee"), SKYRIM_PROJECTILE = damageType("skyrim_projectile"),
		SKYRIM_MAGIC = damageType("skyrim_magic"), SKYRIM_OTHER = damageType("skyrim_other");
	public static final int HURT_MELEE = 0, HURT_PROJECTILE = 1, HURT_MAGIC = 2, HURT_OTHER = 3;
	public static final int HURT_FLAG_BLOCKED_IN_SKYRIM = 1, HURT_FLAG_POWER_ATTACK = 2;
	private static final int STALE_TICKS = 40;  // no list from the client for 2 seconds: remove its stand-ins

	private static final class Visitor {
		final Map<Integer, SkyrimActorEntity> proxies = new HashMap<>();
		int lastUpdateTick;
	}

	private static final Map<UUID, Visitor> VISITORS = new HashMap<>();

	private SkyrimCombat() {}

	private static ResourceKey<DamageType> damageType(String name) {
		return ResourceKey.create(Registries.DAMAGE_TYPE, ReadyPlayer2.id(name));
	}

	public static void init() {
		FabricDefaultAttributeRegistry.register(SKYRIM_ACTOR, LivingEntity.createLivingAttributes());
		PayloadTypeRegistry.serverboundPlay().register(CombatPayloads.Actors.TYPE, CombatPayloads.Actors.CODEC);
		PayloadTypeRegistry.serverboundPlay().register(CombatPayloads.Hurt.TYPE, CombatPayloads.Hurt.CODEC);
		PayloadTypeRegistry.clientboundPlay().register(CombatPayloads.Hit.TYPE, CombatPayloads.Hit.CODEC);
		PayloadTypeRegistry.clientboundPlay().register(CombatPayloads.VisitorDied.TYPE, CombatPayloads.VisitorDied.CODEC);
		ServerPlayNetworking.registerGlobalReceiver(CombatPayloads.Actors.TYPE, (payload, context) -> sync(context.player(), payload.actors()));
		ServerPlayNetworking.registerGlobalReceiver(CombatPayloads.Hurt.TYPE, (payload, context) ->
			hurtPlayer(context.player(), payload.kind(), payload.skyrimDamage(), payload.attacker(), payload.flags()));
		ServerTickEvents.END_SERVER_TICK.register(SkyrimCombat::tick);
		ServerLivingEntityEvents.ALLOW_DEATH.register((entity, source, amount) -> !(entity instanceof ServerPlayer player) || allowDeath(player, source, amount));
		ServerPlayConnectionEvents.DISCONNECT.register((handler, server) -> removeAll(handler.getPlayer().getUUID()));
	}

	private static boolean visiting(ServerPlayer player) {
		return player.level().dimension().equals(BackgroundMode.AWAY);
	}

	/** The client's latest list of Skyrim people near the player: create, move and remove their stand-ins. */
	private static void sync(ServerPlayer player, List<SkyrimActor> actors) {
		if (!visiting(player)) {
			removeAll(player.getUUID());
			return;
		}
		ServerLevel level = player.level();
		Visitor visitor = VISITORS.computeIfAbsent(player.getUUID(), id -> new Visitor());
		visitor.lastUpdateTick = level.getServer().getTickCount();
		Map<Integer, SkyrimActor> live = new HashMap<>();
		for (SkyrimActor a : actors) {
			if (!a.dead()) live.put(a.formId(), a);
		}
		for (Iterator<Map.Entry<Integer, SkyrimActorEntity>> it = visitor.proxies.entrySet().iterator(); it.hasNext(); ) {
			Map.Entry<Integer, SkyrimActorEntity> e = it.next();
			SkyrimActorEntity proxy = e.getValue();
			if (!live.containsKey(e.getKey()) || proxy.isRemoved() || proxy.level() != level) {
				proxy.discard();
				it.remove();
			}
		}
		int before = visitor.proxies.size();
		for (SkyrimActor a : live.values()) {
			SkyrimActorEntity proxy = visitor.proxies.get(a.formId());
			if (proxy == null) {
				proxy = new SkyrimActorEntity(SKYRIM_ACTOR, level);
				proxy.setFormId(a.formId());
				proxy.setOwner(player.getUUID());
				proxy.setSize(a.width(), a.height());
				proxy.snapTo(a.x(), a.y(), a.z(), a.yaw(), 0.0F);
				if (!a.name().isEmpty()) proxy.setCustomName(Component.literal(a.name()));  // for Minecraft's death messages
				if (!level.addFreshEntity(proxy)) continue;
				visitor.proxies.put(a.formId(), proxy);
				continue;
			}
			proxy.setSize(a.width(), a.height());
			proxy.setPos(a.x(), a.y(), a.z());
			proxy.setYRot(a.yaw());
			proxy.setYHeadRot(a.yaw());
		}
		if (visitor.proxies.size() != before) {
			ReadyPlayer2.LOGGER.info("Skyrim combat: {} Skyrim people near {} have hittable stand-ins", visitor.proxies.size(), player.getPlainTextName());
		}
	}

	private static void tick(MinecraftServer server) {
		int now = server.getTickCount();
		for (Iterator<Map.Entry<UUID, Visitor>> it = VISITORS.entrySet().iterator(); it.hasNext(); ) {
			Map.Entry<UUID, Visitor> e = it.next();
			ServerPlayer player = server.getPlayerList().getPlayer(e.getKey());
			Visitor visitor = e.getValue();
			if (player == null || !visiting(player) || now - visitor.lastUpdateTick > STALE_TICKS) {
				visitor.proxies.values().forEach(Entity::discard);
				it.remove();
				continue;
			}
			// Hits land during the tick (melee, sweeps, arrows, fire); one combined hit per person goes to Skyrim.
			for (SkyrimActorEntity proxy : visitor.proxies.values()) {
				CombatPayloads.Hit hit = proxy.takeHit();
				if (hit == null || (hit.damage() <= 0.0F && hit.push() <= 0.0F)) continue;
				if (ServerPlayNetworking.canSend(player, CombatPayloads.Hit.TYPE)) ServerPlayNetworking.send(player, hit);
				ReadyPlayer2.LOGGER.info("Skyrim combat: {} hit {} for {} (push {}{})", player.getPlainTextName(), proxy.getName().getString(),
					String.format("%.1f", hit.damage()), String.format("%.2f", hit.push()), (hit.flags() & SkyrimActorEntity.HIT_CRITICAL) != 0 ? ", critical" : "");
			}
		}
	}

	private static void removeAll(UUID player) {
		Visitor visitor = VISITORS.remove(player);
		if (visitor != null) visitor.proxies.values().forEach(Entity::discard);
	}

	/** Skyrim hit the player ({@code skyrimDamage} is what Skyrim would have taken off its own health). */
	private static void hurtPlayer(ServerPlayer player, int kind, float skyrimDamage, int attackerFormId, int flags) {
		if (!visiting(player) || !player.isAlive() || !(skyrimDamage > 0.0F)) return;
		ServerLevel level = player.level();
		Visitor visitor = VISITORS.get(player.getUUID());
		SkyrimActorEntity attacker = visitor != null ? visitor.proxies.get(attackerFormId) : null;
		// Our own damage types (data/readyplayer2/damage_type), like Minecraft's mob attack, mob projectile and indirect magic
		// but never scaled by Minecraft's difficulty: Skyrim's difficulty has already scaled the hit (owner's test: on Peaceful,
		// Minecraft cancelled every Skyrim hit). Armour, shields, knockback and the red hurt flash stay Minecraft's.
		ResourceKey<DamageType> type = attacker == null ? SKYRIM_OTHER : switch (kind) {
			case HURT_MELEE -> SKYRIM_MELEE;
			case HURT_PROJECTILE -> SKYRIM_PROJECTILE;
			case HURT_MAGIC -> SKYRIM_MAGIC;
			default -> SKYRIM_OTHER;
		};
		DamageSource source = new DamageSource(level.registryAccess().lookupOrThrow(Registries.DAMAGE_TYPE).getOrThrow(type), attacker, attacker);
		float damage = skyrimDamage / SKYRIM_PER_MINECRAFT_DAMAGE;
		float healthBefore = player.getHealth();
		boolean hurt = player.hurtServer(level, source, damage);
		ReadyPlayer2.LOGGER.info("Skyrim combat: {} hit {} for {} Skyrim damage = {} Minecraft: health {} -> {}{}", attacker != null ? attacker.getName().getString()
			: "Skyrim", player.getPlainTextName(), String.format("%.1f", skyrimDamage), String.format("%.1f", damage), String.format("%.1f", healthBefore),
			String.format("%.1f", player.getHealth()), hurt ? "" : " (blocked, or still flashing from the last hit)");
		if (hurt && attacker != null && (flags & HURT_FLAG_POWER_ATTACK) != 0 && !player.isBlocking()) {
			// Power attacks shove harder, like a sprint hit does in Minecraft (SkyCraft).
			player.knockback(0.5, attacker.getX() - player.getX(), attacker.getZ() - player.getZ(), source, damage);
			player.needsSync = true;  // send the new speed to the client, as Minecraft's own hits do
		}
	}

	/** Form id of the Skyrim person behind a damage source, or 0. */
	private static int attackerFormId(DamageSource source) {
		return source.getEntity() instanceof SkyrimActorEntity proxy ? proxy.formId() : 0;
	}

	/**
	 * Fabric asks before a player dies (before totems). While visiting Skyrim, Skyrim decides the death (4.12 item 5): skip
	 * Minecraft's death, put the player's health back, keep everything they carry (principle 7: Minecraft's death rules
	 * cover dying in Minecraft) and tell their Skyrim, which returns them to where they arrived (4.12 item 7, PROPOSED).
	 */
	private static boolean allowDeath(ServerPlayer player, DamageSource source, float amount) {
		if (!visiting(player)) return true;
		for (InteractionHand hand : InteractionHand.values()) {
			if (player.getItemInHand(hand).has(DataComponents.DEATH_PROTECTION)) return true;  // the totem saves them, as in Minecraft
		}
		Component message = player.getCombatTracker().getDeathMessage();
		player.setHealth(player.getMaxHealth());
		player.clearFire();
		player.setAirSupply(player.getMaxAirSupply());
		player.removeAllEffects();
		player.resetFallDistance();
		player.level().getServer().getPlayerList().broadcastSystemMessage(message, false);
		int killer = attackerFormId(source);
		if (ServerPlayNetworking.canSend(player, CombatPayloads.VisitorDied.TYPE)) ServerPlayNetworking.send(player, new CombatPayloads.VisitorDied(killer));
		ReadyPlayer2.LOGGER.info("Skyrim combat: {} died in Skyrim ({}); Skyrim's visitor death instead of Minecraft's", player.getPlainTextName(),
			message.getString());
		return false;
	}

	/** Player.crit hit a stand-in (ServerPlayerCritMixin). */
	public static void markCritical(Entity target) {
		if (target instanceof SkyrimActorEntity proxy) proxy.markCritical();
	}
}
