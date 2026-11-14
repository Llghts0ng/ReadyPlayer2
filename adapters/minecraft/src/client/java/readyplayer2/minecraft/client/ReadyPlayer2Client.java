package readyplayer2.minecraft.client;

import com.mojang.blaze3d.platform.InputConstants;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.fabricmc.fabric.api.client.keymapping.v1.KeyMappingHelper;
import net.fabricmc.fabric.api.client.networking.v1.ClientPlayNetworking;
import net.minecraft.client.KeyMapping;
import readyplayer2.minecraft.ReadyPlayer2;
import readyplayer2.minecraft.network.ShoutPayload;

/** Client half: listens for the shout key (Z by default, rebindable in Options > Controls) and tells the server. */
public class ReadyPlayer2Client implements ClientModInitializer {
	private static final KeyMapping.Category CATEGORY = KeyMapping.Category.register(ReadyPlayer2.id("abilities"));

	@Override
	public void onInitializeClient() {
		KeyMapping shoutKey = KeyMappingHelper.registerKeyMapping(
				new KeyMapping("key.readyplayer2.shout", InputConstants.Type.KEYBOARD, InputConstants.KEY_Z, CATEGORY));

		ClientTickEvents.END_CLIENT_TICK.register(client -> {
			while (shoutKey.consumeClick()) {
				if (client.player != null && ClientPlayNetworking.canSend(ShoutPayload.TYPE)) {
					ClientPlayNetworking.send(ShoutPayload.INSTANCE);
				}
			}
		});
	}
}
