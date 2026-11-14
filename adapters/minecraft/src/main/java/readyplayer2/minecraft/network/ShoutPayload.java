package readyplayer2.minecraft.network;

import net.minecraft.network.RegistryFriendlyByteBuf;
import net.minecraft.network.codec.ByteBufCodecs;
import net.minecraft.network.codec.StreamCodec;
import net.minecraft.network.protocol.common.custom.CustomPacketPayload;
import readyplayer2.minecraft.ReadyPlayer2;

/** Client to server: the shout key went down (pressed = true) or came up. The server does the timing. */
public record ShoutPayload(boolean pressed) implements CustomPacketPayload {
	public static final Type<ShoutPayload> TYPE = new Type<>(ReadyPlayer2.id("shout"));
	public static final StreamCodec<RegistryFriendlyByteBuf, ShoutPayload> CODEC =
			StreamCodec.composite(ByteBufCodecs.BOOL, ShoutPayload::pressed, ShoutPayload::new);

	@Override
	public Type<? extends CustomPacketPayload> type() {
		return TYPE;
	}
}
