package readyplayer2.minecraft.combat;

import io.netty.buffer.ByteBuf;
import java.util.List;
import net.minecraft.network.codec.ByteBufCodecs;
import net.minecraft.network.codec.StreamCodec;
import net.minecraft.network.protocol.common.custom.CustomPacketPayload;
import readyplayer2.minecraft.ReadyPlayer2;

/**
 * Step 5e-2 messages between a visiting player's client (which talks to their Skyrim) and the server (which runs
 * Minecraft's combat). Messages rather than direct calls, so it also works on a real server (master design principle 9).
 */
public final class CombatPayloads {
	private CombatPayloads() {}

	public static final int MAX_ACTORS = 128;

	/** Client to server, every tick while Minecraft moves Steve in Skyrim: the Skyrim people near him (empty: none). */
	public record Actors(List<SkyrimActor> actors) implements CustomPacketPayload {
		public static final Type<Actors> TYPE = new Type<>(ReadyPlayer2.id("skyrim_actors"));
		public static final StreamCodec<ByteBuf, Actors> CODEC = StreamCodec.composite(
				SkyrimActor.CODEC.apply(ByteBufCodecs.list(MAX_ACTORS)), Actors::actors,
				Actors::new);

		@Override
		public Type<? extends CustomPacketPayload> type() {
			return TYPE;
		}
	}

	/** Server to client: Minecraft's combat hit this Skyrim person (SkyrimActorEntity.takeHit); the client tells Skyrim. */
	public record Hit(int formId, float damage, float pushX, float pushZ, float push, int flags, int weapon) implements CustomPacketPayload {
		public static final Type<Hit> TYPE = new Type<>(ReadyPlayer2.id("skyrim_hit"));
		public static final StreamCodec<ByteBuf, Hit> CODEC = StreamCodec.composite(
				ByteBufCodecs.INT, Hit::formId,
				ByteBufCodecs.FLOAT, Hit::damage,
				ByteBufCodecs.FLOAT, Hit::pushX,
				ByteBufCodecs.FLOAT, Hit::pushZ,
				ByteBufCodecs.FLOAT, Hit::push,
				ByteBufCodecs.VAR_INT, Hit::flags,
				ByteBufCodecs.VAR_INT, Hit::weapon,
				Hit::new);

		@Override
		public Type<? extends CustomPacketPayload> type() {
			return TYPE;
		}
	}

	/** Client to server: Skyrim hit Steve for this much Skyrim damage (kind: HURT_*; attacker: form id; flags: HURT_FLAG_*). */
	public record Hurt(int kind, float skyrimDamage, int attacker, int flags) implements CustomPacketPayload {
		public static final Type<Hurt> TYPE = new Type<>(ReadyPlayer2.id("skyrim_hurt"));
		public static final StreamCodec<ByteBuf, Hurt> CODEC = StreamCodec.composite(
				ByteBufCodecs.VAR_INT, Hurt::kind,
				ByteBufCodecs.FLOAT, Hurt::skyrimDamage,
				ByteBufCodecs.INT, Hurt::attacker,
				ByteBufCodecs.VAR_INT, Hurt::flags,
				Hurt::new);

		@Override
		public Type<? extends CustomPacketPayload> type() {
			return TYPE;
		}
	}

	/** Server to client: Steve's health ran out in Skyrim (killer: form id, 0 for none); Skyrim decides what happens. */
	public record VisitorDied(int killer) implements CustomPacketPayload {
		public static final Type<VisitorDied> TYPE = new Type<>(ReadyPlayer2.id("visitor_died"));
		public static final StreamCodec<ByteBuf, VisitorDied> CODEC = StreamCodec.composite(
				ByteBufCodecs.INT, VisitorDied::killer,
				VisitorDied::new);

		@Override
		public Type<? extends CustomPacketPayload> type() {
			return TYPE;
		}
	}
}
