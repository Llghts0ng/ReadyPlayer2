package readyplayer2.minecraft.client.dragonborn;

import net.fabricmc.fabric.api.client.networking.v1.ClientPlayNetworking;
import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.screens.DeathScreen;
import net.minecraft.client.player.LocalPlayer;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import readyplayer2.minecraft.client.avatar.AvatarLink;
import readyplayer2.minecraft.client.avatar.AvatarProto;
import readyplayer2.minecraft.combat.DragonbornCombat;

/**
 * Step 6d-3 (plan: docs/research/dragonborn-combat-in-minecraft.md, step 3): our mobs' hits on the visiting Dragonborn, and
 * his death.
 * <ul>
 * <li>Our server hands every hit on him to us ({@link DragonbornCombat.Hurt}); it goes on to his Skyrim through the event ring,
 * where Skyrim's own hit code lands it on him (adapters/skyrim/src/McMobs.cpp).</li>
 * <li>When his Skyrim health runs out, Skyrim says so ({@link AvatarProto#IN_DRAGON_DIED}); our server kills our player the
 * normal Minecraft way (death screen, death message, respawn at his bed or the world spawn: master design 4.12 item 10,
 * DECIDED by the owner, November 22, 2026). Meanwhile Skyrim marks the visit {@link AvatarProto#DV_DEAD}, so our player does
 * not follow him. Once our player lives again, Skyrim is told where, and starts the visit again there.</li>
 * </ul>
 */
public final class DragonbornDeath {
	private static final Logger LOG = LoggerFactory.getLogger("ReadyPlayer2/DragonbornDeath");
	/** After his death is sent, our player counts as respawned only after this long (the death packet arrives first). */
	private static final long SETTLE_MS = 1000;

	private static long diedAt;  // 0: not dying
	private static boolean sawDeath;

	private DragonbornDeath() {}

	public static void init() {
		ClientPlayNetworking.registerGlobalReceiver(DragonbornCombat.Hurt.TYPE, (hurt, context) -> {
			AvatarLink.pushEvent(AvatarProto.EV_DRAGON_HURT, hurt.attackerId(), hurt.damage(), 0, 0, 0, hurt.kind(), 0);
			LOG.info("Dragonborn death: hurt by mob {} for {} ({}), sent to Skyrim", hurt.attackerId(), String.format("%.1f", hurt.damage()), hurt.kind());
		});
	}

	/** From the input ring (MobSender.drainHits): his Skyrim health ran out. */
	static void died(int cause, int killerId) {
		var died = new DragonbornCombat.Died(cause, killerId);
		if (!ClientPlayNetworking.canSend(died.type())) {
			LOG.warn("Dragonborn death: the server does not take his death (our mod missing there?)");
			return;
		}
		ClientPlayNetworking.send(died);
		diedAt = System.currentTimeMillis();
		sawDeath = false;
		LOG.info("Dragonborn death: his Skyrim health ran out (cause {}, killer {}); our server runs Minecraft's death", cause, killerId);
	}

	/** End of each client tick: once our player lives again after his death, Skyrim is told where. */
	public static void endTick(Minecraft client) {
		if (diedAt == 0) return;
		LocalPlayer player = client.player;
		if (player == null || DragonbornControls.currentVisit() == null) {
			diedAt = 0;  // the world closed or the visit ended
			return;
		}
		boolean dead = !player.isAlive() || client.gui.screen() instanceof DeathScreen;
		if (dead) {
			if (!sawDeath) LOG.info("Dragonborn death: our player died; waiting for the respawn");
			sawDeath = true;
			return;
		}
		if (!sawDeath && System.currentTimeMillis() - diedAt < SETTLE_MS) return;
		// Alive again: respawned (a new player at his bed or the world spawn), or never killed (a totem, creative mode).
		AvatarLink.pushEvent(AvatarProto.EV_DRAGON_RESPAWNED, 0, (float) player.getX(), (float) player.getY(), (float) player.getZ(), 0, 0, 0);
		LOG.info("Dragonborn death: our player {} at ({}, {}, {}); Skyrim follows", sawDeath ? "respawned" : "was not killed",
			String.format("%.1f", player.getX()), String.format("%.1f", player.getY()), String.format("%.1f", player.getZ()));
		diedAt = 0;
	}
}
