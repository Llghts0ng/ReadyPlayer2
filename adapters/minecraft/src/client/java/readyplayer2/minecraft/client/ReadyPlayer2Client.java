package readyplayer2.minecraft.client;

import com.mojang.blaze3d.platform.InputConstants;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.fabricmc.fabric.api.client.keymapping.v1.KeyMappingHelper;
import net.fabricmc.fabric.api.client.networking.v1.ClientPlayNetworking;
import net.minecraft.client.KeyMapping;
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
		KeyMapping shoutKey = KeyMappingHelper.registerKeyMapping(
				new KeyMapping("key.readyplayer2.shout", InputConstants.Type.KEYBOARD, InputConstants.KEY_Z, CATEGORY));

		// The bridge to the local hub (master design section 12, step 3).
		BridgeCommands.register();
		BridgeClient.start();

		ClientPlayNetworking.registerGlobalReceiver(BackgroundPayload.TYPE,
				(payload, context) -> ClientBackgroundMode.set(context.client(), payload.on()));

		ClientTickEvents.END_CLIENT_TICK.register(client -> {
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
