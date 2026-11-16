package readyplayer2.minecraft.combat;

import io.netty.buffer.ByteBuf;
import net.minecraft.network.codec.ByteBufCodecs;
import net.minecraft.network.codec.StreamCodec;

/**
 * Step 5e-2: one Skyrim person near Steve, as Skyrim lists them (adapters/skyrim/src/SteveCombat.cpp): form id, flags
 * (AvatarProto.ACTOR_*), feet in the away dimension's coordinates (Skyrim's), Minecraft yaw, size in blocks, display name.
 */
public record SkyrimActor(int formId, int flags, float x, float y, float z, float yaw, float width, float height, String name) {
	public static final int HOSTILE = 1, DEAD = 2, ESSENTIAL = 4, IN_COMBAT = 8;

	public static final StreamCodec<ByteBuf, SkyrimActor> CODEC = StreamCodec.composite(
			ByteBufCodecs.INT, SkyrimActor::formId,
			ByteBufCodecs.VAR_INT, SkyrimActor::flags,
			ByteBufCodecs.FLOAT, SkyrimActor::x,
			ByteBufCodecs.FLOAT, SkyrimActor::y,
			ByteBufCodecs.FLOAT, SkyrimActor::z,
			ByteBufCodecs.FLOAT, SkyrimActor::yaw,
			ByteBufCodecs.FLOAT, SkyrimActor::width,
			ByteBufCodecs.FLOAT, SkyrimActor::height,
			ByteBufCodecs.stringUtf8(64), SkyrimActor::name,
			SkyrimActor::new);

	public boolean dead() {
		return (flags & DEAD) != 0;
	}
}
