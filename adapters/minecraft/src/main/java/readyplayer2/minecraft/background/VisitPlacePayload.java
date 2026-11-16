package readyplayer2.minecraft.background;

import io.netty.buffer.ByteBuf;
import net.minecraft.network.codec.ByteBufCodecs;
import net.minecraft.network.codec.StreamCodec;
import net.minecraft.network.protocol.common.custom.CustomPacketPayload;
import readyplayer2.minecraft.ReadyPlayer2;

/**
 * Client to server (step 5e-4): put me here inside the away dimension, where the visited world has my character (after a
 * door, a load or fast travel there). A message rather than a direct call, so it also works on a real server
 * (master design principle 9).
 */
public record VisitPlacePayload(double x, double y, double z, float yaw, float pitch) implements CustomPacketPayload {
	public static final Type<VisitPlacePayload> TYPE = new Type<>(ReadyPlayer2.id("visit_place"));
	public static final StreamCodec<ByteBuf, VisitPlacePayload> CODEC = StreamCodec.composite(
			ByteBufCodecs.DOUBLE, VisitPlacePayload::x,
			ByteBufCodecs.DOUBLE, VisitPlacePayload::y,
			ByteBufCodecs.DOUBLE, VisitPlacePayload::z,
			ByteBufCodecs.FLOAT, VisitPlacePayload::yaw,
			ByteBufCodecs.FLOAT, VisitPlacePayload::pitch,
			VisitPlacePayload::new);

	@Override
	public Type<? extends CustomPacketPayload> type() {
		return TYPE;
	}
}
