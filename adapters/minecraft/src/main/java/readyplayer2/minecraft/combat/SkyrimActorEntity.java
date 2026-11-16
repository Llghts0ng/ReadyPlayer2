// Adapted from SkyCraft's combat/SkyrimActorEntity.java (https://github.com/chasmlol/SkyCraft), Copyright (c) 2026
// chasmlol, MIT License; see third_party/skycraft.md. Changes for Ready Player-2 are GPL-3.0-or-later.
package readyplayer2.minecraft.combat;

import java.util.UUID;
import net.minecraft.network.syncher.EntityDataAccessor;
import net.minecraft.network.syncher.EntityDataSerializers;
import net.minecraft.network.syncher.SynchedEntityData;
import net.minecraft.server.level.ServerLevel;
import net.minecraft.sounds.SoundEvent;
import net.minecraft.tags.DamageTypeTags;
import net.minecraft.tags.ItemTags;
import net.minecraft.world.damagesource.DamageSource;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.EntityDimensions;
import net.minecraft.world.entity.EntityType;
import net.minecraft.world.entity.HumanoidArm;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.entity.Pose;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.entity.projectile.Projectile;
import net.minecraft.world.item.ItemStack;
import net.minecraft.world.item.Items;
import net.minecraft.world.level.Level;
import org.jspecify.annotations.Nullable;

/**
 * Step 5e-2: an invisible stand-in for one Skyrim person, so Minecraft's own combat (swords, crits, sweeps,
 * enchantments, attack cooldown, bows, tridents) can target and hit them. What it receives is gathered into one hit per
 * tick and sent to the real person in Skyrim; its own health never drops. It belongs to the visiting player whose Skyrim
 * the person lives in; other players' attacks do nothing to it.
 */
public class SkyrimActorEntity extends LivingEntity {
	public static final int HIT_CRITICAL = 1, HIT_PROJECTILE = 2, HIT_SWEEP = 4, HIT_FIRE = 8;
	public static final int WEAPON_UNARMED = 0, WEAPON_BLADE = 1, WEAPON_AXE = 2, WEAPON_BLUNT = 3, WEAPON_PIERCE = 4, WEAPON_ARROW = 5;

	private static final EntityDataAccessor<Integer> FORM_ID = SynchedEntityData.defineId(SkyrimActorEntity.class, EntityDataSerializers.INT);
	private static final EntityDataAccessor<Float> WIDTH = SynchedEntityData.defineId(SkyrimActorEntity.class, EntityDataSerializers.FLOAT);
	private static final EntityDataAccessor<Float> HEIGHT = SynchedEntityData.defineId(SkyrimActorEntity.class, EntityDataSerializers.FLOAT);

	private @Nullable UUID owner;  // server side: the visiting player whose Skyrim this person is in

	// This tick's hit, sent to Skyrim by SkyrimCombat after every attack of the tick has landed
	// (Player.attack adds its sprint and enchantment knockback after hurtServer returns).
	private float pendingDamage;
	private int pendingFlags;
	private int pendingWeapon;
	private double pushX, pushZ;
	private float pushStrength;
	private boolean hitThisTick;

	public SkyrimActorEntity(EntityType<? extends SkyrimActorEntity> type, Level level) {
		super(type, level);
		this.setNoGravity(true);
		this.noPhysics = true;
		this.setInvisible(true);
		this.setSilent(true);
	}

	public int formId() {
		return this.entityData.get(FORM_ID);
	}

	public void setFormId(int formId) {
		this.entityData.set(FORM_ID, formId);
	}

	public void setOwner(UUID owner) {
		this.owner = owner;
	}

	@Override
	protected void defineSynchedData(SynchedEntityData.Builder builder) {
		super.defineSynchedData(builder);
		builder.define(FORM_ID, 0);
		builder.define(WIDTH, 0.6F);
		builder.define(HEIGHT, 1.8F);
	}

	public void setSize(float width, float height) {
		if (Math.abs(this.entityData.get(WIDTH) - width) > 0.01F || Math.abs(this.entityData.get(HEIGHT) - height) > 0.01F) {
			this.entityData.set(WIDTH, width);
			this.entityData.set(HEIGHT, height);
			this.refreshDimensions();
		}
	}

	@Override
	public void onSyncedDataUpdated(EntityDataAccessor<?> accessor) {
		super.onSyncedDataUpdated(accessor);
		if (WIDTH.equals(accessor) || HEIGHT.equals(accessor)) this.refreshDimensions();
	}

	@Override
	protected EntityDimensions getDefaultDimensions(Pose pose) {
		return EntityDimensions.scalable(this.entityData.get(WIDTH), this.entityData.get(HEIGHT));
	}

	@Override
	public boolean isInvulnerableTo(ServerLevel level, DamageSource source) {
		// Only the player whose Skyrim this is can hurt the person (ours: several visitors may share the away dimension).
		if (source.getEntity() instanceof Player player && owner != null && !owner.equals(player.getUUID())) return true;
		return super.isInvulnerableTo(level, source);
	}

	@Override
	protected void actuallyHurt(ServerLevel level, DamageSource source, float dmg) {
		// Minecraft has applied everything (crit, Sharpness, Strength, attack cooldown, invulnerability frames).
		// Hand the result to Skyrim instead of lowering our own health.
		if (this.isInvulnerableTo(level, source) || dmg <= 0.0F) return;
		this.pendingDamage += dmg;
		if (source.getDirectEntity() instanceof Projectile) this.pendingFlags |= HIT_PROJECTILE;
		this.pendingWeapon = weaponClass(source);
		if (source.is(DamageTypeTags.IS_FIRE)) this.pendingFlags |= HIT_FIRE;
		this.hitThisTick = true;
		this.getCombatTracker().recordDamage(source, dmg);
	}

	@Override
	public void knockback(double power, double xd, double zd, DamageSource source, float damage, boolean comesFromEffect) {
		// Skyrim owns this person's position: add the push up as LivingEntity.knockback does (half the speed so far, plus
		// `power` away from the attacker, towards -(xd, zd)), so a sprint hit is the normal 0.4 plus its own push. Skyrim
		// plays the resulting push (SteveCombat.cpp Knockback). Knockback resistance is Skyrim's side (by size).
		double len = Math.sqrt(xd * xd + zd * zd);
		if (len > 1e-6 && power > 0.0) {
			double vx = this.pushX * this.pushStrength / 2.0 - xd / len * power;
			double vz = this.pushZ * this.pushStrength / 2.0 - zd / len * power;
			double speed = Math.sqrt(vx * vx + vz * vz);
			if (speed > 1e-6) {
				this.pushStrength = (float) speed;
				this.pushX = vx / speed;
				this.pushZ = vz / speed;
			}
		}
		this.hitThisTick = true;
	}

	/** Player.crit() was called on us this tick. */
	public void markCritical() {
		this.pendingFlags |= HIT_CRITICAL;
	}

	/** Which kind of Skyrim weapon impact this hit should look and sound like. */
	private static int weaponClass(DamageSource source) {
		if (source.getDirectEntity() instanceof net.minecraft.world.entity.projectile.arrow.ThrownTrident) return WEAPON_PIERCE;
		if (source.getDirectEntity() instanceof Projectile) return WEAPON_ARROW;
		ItemStack weapon = source.getWeaponItem();
		if (weapon == null && source.getEntity() instanceof LivingEntity attacker) weapon = attacker.getMainHandItem();
		if (weapon == null || weapon.isEmpty()) return WEAPON_UNARMED;
		if (weapon.is(ItemTags.SWORDS)) return WEAPON_BLADE;
		if (weapon.is(ItemTags.AXES)) return WEAPON_AXE;
		if (weapon.is(Items.TRIDENT)) return WEAPON_PIERCE;
		return WEAPON_BLUNT;
	}

	/** This tick's hit, then cleared; null if nothing hit us. */
	public CombatPayloads.@Nullable Hit takeHit() {
		if (!this.hitThisTick) return null;
		var hit = new CombatPayloads.Hit(this.formId(), this.pendingDamage, (float) this.pushX, (float) this.pushZ, this.pushStrength, this.pendingFlags,
			this.pendingWeapon);
		this.pendingDamage = 0.0F;
		this.pendingFlags = 0;
		this.pushX = this.pushZ = 0.0;
		this.pushStrength = 0.0F;
		this.hitThisTick = false;
		return hit;
	}

	@Override
	public void tick() {
		// Position and rotation come from Skyrim (SkyrimCombat); keep hurt timers and fire ticking.
		this.baseTick();
		this.setHealth(this.getMaxHealth());
	}

	@Override
	public boolean isPushable() {
		return false;
	}

	@Override
	protected void doPush(Entity entity) {
	}

	@Override
	public boolean canBeCollidedWith(@Nullable Entity other) {
		return false;
	}

	@Override
	public boolean shouldShowName() {
		return false;
	}

	@Override
	public boolean shouldBeSaved() {
		return false;
	}

	@Override
	protected @Nullable SoundEvent getHurtSound(DamageSource source) {
		return null;  // Skyrim plays the person's own pain sounds
	}

	@Override
	protected @Nullable SoundEvent getDeathSound() {
		return null;
	}

	@Override
	public HumanoidArm getMainArm() {
		return HumanoidArm.RIGHT;
	}
}
