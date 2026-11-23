package readyplayer2.minecraft.client.dragonborn;

import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;
import net.minecraft.client.Minecraft;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.entity.decoration.ArmorStand;
import net.minecraft.world.entity.monster.Enemy;
import net.minecraft.world.entity.player.Player;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import readyplayer2.minecraft.client.avatar.AvatarLink;
import readyplayer2.minecraft.client.avatar.AvatarProto;

/**
 * Step 6d-1 (plan: docs/research/dragonborn-combat-in-minecraft.md, confirmed by the owner, November 20, 2026): while the
 * Dragonborn visits, the living mobs near him (up to {@link AvatarProto#MAX_MOBS}, nearest first, within
 * {@link #RANGE} blocks) are written to the avatar link every tick. Skyrim keeps an invisible stand-in for each, so its own
 * combat can hit them (adapters/skyrim/src/McMobs.cpp). Players are left out for now (other visitors come with multiplayer).
 */
public final class MobSender {
	private static final Logger LOG = LoggerFactory.getLogger("ReadyPlayer2/MobSender");
	public static final double RANGE = 24.0;

	private static boolean sending;
	private static int frame;
	private static long lastReport;

	private MobSender() {}

	/**
	 * Step 6d-2, each frame while he visits (SkyrimControls.beginFrame): his hits from Skyrim's message ring go to the server,
	 * which hurts the mob the Minecraft way (readyplayer2.minecraft.combat.DragonbornCombat). Everything else in the ring is
	 * Steve's input and is dropped here.
	 */
	public static void drainHits() {
		AvatarLink.drainInput((type, code, a, b, c) -> {
			if (type == AvatarProto.IN_DRAGON_USE) {
				use(code != 0);
				return;
			}
			if (type == AvatarProto.IN_DRAGON_DIED) {  // step 6d-3
				DragonbornDeath.died(code, a);
				return;
			}
			if (type != AvatarProto.IN_DRAGON_HIT) return;
			var hit = new readyplayer2.minecraft.combat.DragonbornCombat.Hit(a, code & 15, code >> 4, b / 100.0F);
			if (net.fabricmc.fabric.api.client.networking.v1.ClientPlayNetworking.canSend(hit.type())) {
				net.fabricmc.fabric.api.client.networking.v1.ClientPlayNetworking.send(hit);
			} else {
				LOG.warn("Mob table: the server does not take the Dragonborn's hits (our mod missing there?)");
			}
		});
	}

	private static boolean useHeld;

	/**
	 * 6d-2 polish (owner, November 22, 2026): his Skyrim Activate key (E) is our Use key (right click), so he opens doors and
	 * chests, sleeps in beds and trades with villagers the Minecraft way. Held down, it keeps using (eating, for example).
	 */
	private static void use(boolean down) {
		Minecraft minecraft = Minecraft.getInstance();
		var keyUse = minecraft.options.keyUse;
		if (down && !useHeld) net.minecraft.client.KeyMapping.click(((readyplayer2.minecraft.client.mixin.KeyMappingAccessor) keyUse).readyplayer2$key());
		keyUse.setDown(down);
		useHeld = down;
		LOG.info("Mob table: his Activate key {} (our Use)", down ? "down" : "up");
	}

	/** End of each client tick. */
	public static void endTick(Minecraft client) {
		LocalPlayer player = client.player;
		boolean visiting = player != null && client.level != null && DragonbornControls.currentVisit() != null;
		if (!visiting && useHeld) use(false);  // the visit ended with E held
		if (!visiting) {
			if (sending) {
				sending = false;
				AvatarLink.writeMobs(List.of(), ++frame);  // Skyrim removes its stand-ins
				LOG.info("Mob table: stopped (the Dragonborn left)");
			}
			return;
		}
		if (!sending) {
			sending = true;
			LOG.info("Mob table: sending the mobs within {} blocks to Skyrim", (int) RANGE);
		}
		// Dying mobs stay in the list (health 0) while Minecraft shows them falling over, so Skyrim's enemy health bar empties
		// before the stand-in goes (owner's test of 0.97: a killed rabbit's bar stayed partly full).
		List<LivingEntity> near = client.level.getEntitiesOfClass(LivingEntity.class, player.getBoundingBox().inflate(RANGE),
			e -> e != player && !e.isRemoved() && !(e instanceof Player) && !(e instanceof ArmorStand));
		near.sort(Comparator.comparingDouble(e -> e.distanceToSqr(player)));
		List<AvatarLink.Mob> mobs = new ArrayList<>(Math.min(near.size(), AvatarProto.MAX_MOBS));
		for (LivingEntity e : near) {
			if (mobs.size() >= AvatarProto.MAX_MOBS) break;
			// Villagers and traders get a person stand-in in Skyrim (to be talked to later), every other mob a creature.
			int flags = (e instanceof Enemy ? AvatarProto.MOB_HOSTILE : 0)
				| (e instanceof net.minecraft.world.entity.npc.villager.AbstractVillager ? AvatarProto.MOB_TALKS : 0);
			mobs.add(new AvatarLink.Mob(e.getId(), flags, e.getX(), e.getY(), e.getZ(), e.yBodyRot, e.getBbWidth(), e.getBbHeight(),
				e.isAlive() ? e.getHealth() : 0.0F, e.getMaxHealth(), e.getName().getString()));
		}
		AvatarLink.writeMobs(mobs, ++frame);
		long now = System.currentTimeMillis();
		if (now - lastReport > 5000) {
			lastReport = now;
			LOG.info("Mob table: {} mobs sent to Skyrim{}", mobs.size(), mobs.isEmpty() ? "" : " (nearest: " + mobs.get(0).name() + ")");
		}
	}
}
