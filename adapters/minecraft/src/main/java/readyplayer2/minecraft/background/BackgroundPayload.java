package readyplayer2.minecraft.background;

import net.minecraft.network.RegistryFriendlyByteBuf;
import net.minecraft.network.codec.ByteBufCodecs;
import net.minecraft.network.codec.StreamCodec;
import net.minecraft.network.protocol.common.custom.CustomPacketPayload;
import readyplayer2.minecraft.ReadyPlayer2;

/** Server to client: switch the client's background mode on or off (master design 4.11). */
public record BackgroundPayload(boolean on) implements CustomPacketPayload {
	public static final Type<BackgroundPayload> TYPE = new Type<>(ReadyPlayer2.id("background"));
	public static final StreamCodec<RegistryFriendlyByteBuf, BackgroundPayload> CODEC =
			StreamCodec.composite(ByteBufCodecs.BOOL, BackgroundPayload::on, BackgroundPayload::new);

	@Override
	public Type<? extends CustomPacketPayload> type() {
		return TYPE;
	}
}
