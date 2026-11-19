package readyplayer2.minecraft.network;

import net.minecraft.network.RegistryFriendlyByteBuf;
import net.minecraft.network.codec.ByteBufCodecs;
import net.minecraft.network.codec.StreamCodec;
import net.minecraft.network.protocol.common.custom.CustomPacketPayload;
import readyplayer2.minecraft.ReadyPlayer2;

/**
 * Client to server (step 5d-7): this player is now (true) or no longer (false) the visiting Dragonborn, moved by Skyrim's
 * physics in their own Skyrim. The server then stops sending them back when their moves do not fit Minecraft's own rules
 * ({@code DragonbornGuest}, {@code ServerMoveCheckMixin}).
 */
public record DragonbornVisitPayload(boolean visiting) implements CustomPacketPayload {
	public static final Type<DragonbornVisitPayload> TYPE = new Type<>(ReadyPlayer2.id("dragonborn_visit"));
	public static final StreamCodec<RegistryFriendlyByteBuf, DragonbornVisitPayload> CODEC =
			StreamCodec.composite(ByteBufCodecs.BOOL, DragonbornVisitPayload::visiting, DragonbornVisitPayload::new);

	@Override
	public Type<? extends CustomPacketPayload> type() {
		return TYPE;
	}
}
