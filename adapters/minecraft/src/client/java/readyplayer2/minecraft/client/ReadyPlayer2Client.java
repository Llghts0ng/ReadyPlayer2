package readyplayer2.minecraft.client;

import com.mojang.blaze3d.platform.InputConstants;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.fabricmc.fabric.api.client.keymapping.v1.KeyMappingHelper;
import net.fabricmc.fabric.api.client.networking.v1.ClientPlayNetworking;
import net.fabricmc.fabric.api.client.screen.v1.ScreenEvents;
import net.fabricmc.fabric.api.client.screen.v1.Screens;
import net.minecraft.client.KeyMapping;
import net.minecraft.client.gui.components.Button;
import net.minecraft.client.gui.screens.PauseScreen;
import net.minecraft.network.chat.Component;
import readyplayer2.minecraft.client.avatar.AvatarLink;
import readyplayer2.minecraft.client.avatar.SkyrimControls;
import readyplayer2.minecraft.ReadyPlayer2;
import readyplayer2.minecraft.background.BackgroundPayload;
import readyplayer2.minecraft.client.background.ClientBackgroundMode;
import readyplayer2.minecraft.client.bridge.BridgeClient;
import readyplayer2.minecraft.client.bridge.BridgeCommands;
import readyplayer2.minecraft.network.ShoutPayload;

/**
 * Client half: reports when the shout key (Z by default, rebindable in Options > Controls) goes down
 * and comes up. Hold it longer for more words. The sampled sounds load through
 * {@link readyplayer2.minecraft.client.mixin.PackRepositoryMixin}.
 */
public class ReadyPlayer2Client implements ClientModInitializer {
	private static final KeyMapping.Category CATEGORY = KeyMapping.Category.register(ReadyPlayer2.id("abilities"));
	private boolean wasDown;

	@Override
	public void onInitializeClient() {
		// The Dragonborn's drawing mode (triangles, for smooth shading with Iris), registered with Minecraft's pipelines early.
		readyplayer2.minecraft.client.dragonborn.DragonbornRenderTypes.TRIANGLES_CUTOUT.getLocation();
		KeyMapping shoutKey = KeyMappingHelper.registerKeyMapping(
				new KeyMapping("key.readyplayer2.shout", InputConstants.Type.KEYBOARD, InputConstants.KEY_Z, CATEGORY));

		// The bridge to the local hub (master design section 12, step 3).
		BridgeCommands.register();
		BridgeClient.start();
		readyplayer2.minecraft.client.visit.SkyrimPeople.init();  // step 5e-2
		readyplayer2.minecraft.client.dragonborn.DragonbornDeath.init();  // step 6d-3: our hits on the visiting Dragonborn, his death
		readyplayer2.minecraft.client.dragonborn.DragonbornMode.register();  // step 5d-2 (TEMPORARY /dragonborn test command)

		ClientPlayNetworking.registerGlobalReceiver(BackgroundPayload.TYPE,
				(payload, context) -> ClientBackgroundMode.set(context.client(), payload.on()));

		// TEMPORARY, for testing (owner, November 15, 2026): while Steve is in Skyrim, Esc opens Minecraft's pause menu and
		// this button opens Skyrim's own menu (save, load, map, journal). Final rule: each character has only its own
		// menus, in any world (master design principle 20); saving the visited world will then be Ready Player-2's job.
		ScreenEvents.AFTER_INIT.register((client, screen, width, height) -> {
			if (!(screen instanceof PauseScreen) || !SkyrimControls.active()) return;
			Screens.getWidgets(screen).add(Button.builder(Component.literal("Skyrim menu (testing)"), button -> {
				AvatarLink.requestSkyrimMenu();
				client.gui.setScreen(null);
			}).bounds(4, 4, 120, 20).build());
		});

		// Launcher L3c (launcher plan): joining other players goes through the launcher's Find World screen, so the title
		// screen's Multiplayer button is hidden. Realms stays (not part of Ready Player-2's sessions, but the player's own).
		Component multiplayer = Component.translatable("menu.multiplayer");
		ScreenEvents.AFTER_INIT.register((client, screen, width, height) -> {
			if (!(screen instanceof net.minecraft.client.gui.screens.TitleScreen)) return;
			for (var widget : Screens.getWidgets(screen))
				if (widget instanceof Button button && button.getMessage().equals(multiplayer)) button.visible = false;
		});

		ClientTickEvents.END_CLIENT_TICK.register(client -> {
			readyplayer2.minecraft.client.dragonborn.DragonbornMode.endTick(client);  // launcher: the traveller's body, before "ready"
			readyplayer2.minecraft.client.bridge.ReadySignal.endTick(client);  // launcher L2b: "ready" once the player can move
			readyplayer2.minecraft.client.bridge.WorldStart.endTick(client);  // launcher L4b-2: open or make the named world
			readyplayer2.minecraft.client.bridge.WorldShare.endTick(client);  // launcher L3c: the host's world open to the session
			readyplayer2.minecraft.client.bridge.TripFocus.endTick(client);  // launcher L2c: the mouse after a trip arrives
			readyplayer2.minecraft.client.visit.SteveVisit.endTick(client);  // step 5e-4: Minecraft movement for Steve in Skyrim
			readyplayer2.minecraft.client.visit.SkyrimPeople.endTick(client);  // step 5e-2: Skyrim's people, for Minecraft's combat
			readyplayer2.minecraft.client.dragonborn.TerrainSender.endTick(client);  // step 5d-7a: our terrain for the Dragonborn in Skyrim
			readyplayer2.minecraft.client.dragonborn.MobSender.endTick(client);  // step 6d-1: the mobs near him, for Skyrim's stand-ins
			readyplayer2.minecraft.client.dragonborn.DragonbornDeath.endTick(client);  // step 6d-3: his respawn, for Skyrim
			while (shoutKey.consumeClick()) {
				// Clicks are not used; the held state below is what matters.
			}
			boolean down = shoutKey.isDown() && client.player != null;
			if (down != wasDown && ClientPlayNetworking.canSend(ShoutPayload.TYPE)) {
				ClientPlayNetworking.send(new ShoutPayload(down));
			}
			wasDown = down;
		});
	}
}
