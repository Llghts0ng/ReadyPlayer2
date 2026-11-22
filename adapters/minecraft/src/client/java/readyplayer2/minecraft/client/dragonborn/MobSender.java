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
			if (type != AvatarProto.IN_DRAGON_HIT) return;
			var hit = new readyplayer2.minecraft.combat.DragonbornCombat.Hit(a, code & 15, code >> 4, b / 100.0F);
			if (net.fabricmc.fabric.api.client.networking.v1.ClientPlayNetworking.canSend(hit.type())) {
				net.fabricmc.fabric.api.client.networking.v1.ClientPlayNetworking.send(hit);
			} else {
				LOG.warn("Mob table: the server does not take the Dragonborn's hits (our mod missing there?)");
			}
		});
	}

	/** End of each client tick. */
	public static void endTick(Minecraft client) {
		LocalPlayer player = client.player;
		boolean visiting = player != null && client.level != null && DragonbornControls.currentVisit() != null;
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
		List<LivingEntity> near = client.level.getEntitiesOfClass(LivingEntity.class, player.getBoundingBox().inflate(RANGE),
			e -> e != player && e.isAlive() && !(e instanceof Player) && !(e instanceof ArmorStand));
		near.sort(Comparator.comparingDouble(e -> e.distanceToSqr(player)));
		List<AvatarLink.Mob> mobs = new ArrayList<>(Math.min(near.size(), AvatarProto.MAX_MOBS));
		for (LivingEntity e : near) {
			if (mobs.size() >= AvatarProto.MAX_MOBS) break;
			mobs.add(new AvatarLink.Mob(e.getId(), e instanceof Enemy, e.getX(), e.getY(), e.getZ(), e.yBodyRot, e.getBbWidth(), e.getBbHeight(),
				e.getHealth(), e.getMaxHealth(), e.getName().getString()));
		}
		AvatarLink.writeMobs(mobs, ++frame);
		long now = System.currentTimeMillis();
		if (now - lastReport > 5000) {
			lastReport = now;
			LOG.info("Mob table: {} mobs sent to Skyrim{}", mobs.size(), mobs.isEmpty() ? "" : " (nearest: " + mobs.get(0).name() + ")");
		}
	}
}
