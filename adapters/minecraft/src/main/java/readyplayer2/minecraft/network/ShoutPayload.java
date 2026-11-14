package readyplayer2.minecraft.network;

import net.minecraft.network.RegistryFriendlyByteBuf;
import net.minecraft.network.codec.StreamCodec;
import net.minecraft.network.protocol.common.custom.CustomPacketPayload;
import readyplayer2.minecraft.ReadyPlayer2;

/** Client to server: "I pressed the shout key." It carries no data; the server works out the rest. */
public record ShoutPayload() implements CustomPacketPayload {
	public static final ShoutPayload INSTANCE = new ShoutPayload();
	public static final Type<ShoutPayload> TYPE = new Type<>(ReadyPlayer2.id("shout"));
	public static final StreamCodec<RegistryFriendlyByteBuf, ShoutPayload> CODEC = StreamCodec.unit(INSTANCE);

	@Override
	public Type<? extends CustomPacketPayload> type() {
		return TYPE;
	}
}
