package readyplayer2.minecraft.visit;

/**
 * Step 5d-7 (the Dragonborn visiting Minecraft): while our own client's player is the Dragonborn, Skyrim moves him by its
 * own rules, so this server must not send him back when his box touches a block it did not touch before (owner's test,
 * November 19, 2026: jumping up blocks and long falls stuttered; the server quietly corrected each such move).
 * <p>
 * Single player only for now: the client sets this in the same Java process, and only the world's owner is affected
 * ({@code ServerMoveCheckMixin}). PROPOSED (Claude Code): a server with other players needs a payload instead, as
 * {@code VisitPlacePayload} does for Steve's visits.
 */
public final class DragonbornGuest {
	public static volatile boolean ownerVisiting;

	private DragonbornGuest() {}
}
