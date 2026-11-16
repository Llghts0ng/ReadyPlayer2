// Partly adapted from SkyCraft's client/ProxySync.java and client/InputBridge.java (https://github.com/chasmlol/SkyCraft),
// Copyright (c) 2026 chasmlol, MIT License; see third_party/skycraft.md. Changes for Ready Player-2 are GPL-3.0-or-later.
package readyplayer2.minecraft.client.visit;

import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import net.fabricmc.fabric.api.client.networking.v1.ClientPlayNetworking;
import net.fabricmc.fabric.api.client.rendering.v1.EntityRendererRegistry;
import net.minecraft.client.Minecraft;
import net.minecraft.client.renderer.entity.NoopRenderer;
import net.minecraft.world.entity.Entity;
import readyplayer2.minecraft.ReadyPlayer2;
import readyplayer2.minecraft.client.avatar.AvatarLink;
import readyplayer2.minecraft.client.avatar.AvatarProto;
import readyplayer2.minecraft.combat.CombatPayloads;
import readyplayer2.minecraft.combat.SkyrimActor;
import readyplayer2.minecraft.combat.SkyrimActorEntity;
import readyplayer2.minecraft.combat.SkyrimCombat;

/**
 * Step 5e-2, the client's part of combat with Skyrim's people (the server's part is SkyrimCombat). While Minecraft moves
 * Steve in Skyrim it passes Skyrim's list of nearby people to the server every tick, keeps the client's copies of their
 * stand-ins exactly where Skyrim has them this frame (so the crosshair and reach match what is on screen), and passes on
 * to Skyrim what the server reports: hits on those people, and Steve's death there. Skyrim's hits on Steve go the other
 * way (hurt).
 */
public final class SkyrimPeople {
	private static final List<SkyrimActor> ACTORS = new ArrayList<>();
	private static final Map<Integer, SkyrimActor> BY_ID = new HashMap<>();
	private static boolean sentAny;

	private SkyrimPeople() {}

	public static void init() {
		EntityRendererRegistry.register(SkyrimCombat.SKYRIM_ACTOR, NoopRenderer::new);  // Skyrim draws the real person
		ClientPlayNetworking.registerGlobalReceiver(CombatPayloads.Hit.TYPE, (hit, context) ->
			AvatarLink.pushEvent(AvatarProto.EV_HIT_ACTOR, hit.formId(), hit.damage(), hit.pushX(), hit.pushZ(), hit.push(), hit.flags(), hit.weapon()));
		ClientPlayNetworking.registerGlobalReceiver(CombatPayloads.VisitorDied.TYPE, (died, context) -> {
			ReadyPlayer2.LOGGER.info("Skyrim combat: Steve died in Skyrim; Skyrim returns him to where he arrived");
			AvatarLink.pushEvent(AvatarProto.EV_VISITOR_DIED, died.killer(), 0, 0, 0, 0, 0, 0);
		});
	}

	/** End of each client tick: Skyrim's people near Steve to the server (an empty list once, when that stops). */
	public static void endTick(Minecraft minecraft) {
		boolean on = SteveVisit.moving();
		if (on && !AvatarLink.readActors(ACTORS)) return;  // nothing readable this tick: keep the last list
		if (!on) {
			if (!sentAny) return;
			ACTORS.clear();
		}
		if (ClientPlayNetworking.canSend(CombatPayloads.Actors.TYPE)) {
			ClientPlayNetworking.send(new CombatPayloads.Actors(List.copyOf(ACTORS.subList(0, Math.min(ACTORS.size(), CombatPayloads.MAX_ACTORS)))));
		}
		sentAny = on;
	}

	/** Each frame, before Minecraft picks what the crosshair is on: stand-ins exactly where Skyrim has the people now. */
	public static void frame(Minecraft minecraft) {
		if (minecraft.level == null || !SteveVisit.moving() || !AvatarLink.readActors(ACTORS)) return;
		BY_ID.clear();
		for (SkyrimActor a : ACTORS) BY_ID.put(a.formId(), a);
		for (Entity entity : minecraft.level.entitiesForRendering()) {
			if (!(entity instanceof SkyrimActorEntity proxy)) continue;
			SkyrimActor a = BY_ID.get(proxy.formId());
			if (a == null) continue;
			proxy.setSize(a.width(), a.height());
			proxy.setPos(a.x(), a.y(), a.z());
			proxy.xo = a.x();
			proxy.yo = a.y();
			proxy.zo = a.z();
			proxy.setYRot(a.yaw());
			proxy.yRotO = a.yaw();
		}
	}

	/** Skyrim hit Steve (from Skyrim's input ring): the server applies it as Minecraft damage. */
	public static void hurt(int kind, float skyrimDamage, int attacker, int flags) {
		if (ClientPlayNetworking.canSend(CombatPayloads.Hurt.TYPE)) ClientPlayNetworking.send(new CombatPayloads.Hurt(kind, skyrimDamage, attacker, flags));
	}
}
