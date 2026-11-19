package readyplayer2.minecraft.visit;

import java.util.Set;
import java.util.UUID;
import java.util.concurrent.ConcurrentHashMap;

/**
 * Step 5d-7 (the Dragonborn visiting Minecraft): players whose own Skyrim moves them by Skyrim's rules. This server must not
 * send them back when their box touches a block it did not touch before (owner's test, November 19, 2026: jumping up
 * blocks and long falls stuttered; the server quietly corrected each such move). Each player's own client says so
 * ({@code DragonbornVisitPayload}), so it works with several players (owner, November 19: your own Dragonborn must stay
 * exactly in sync; other visitors being slightly off matters less). PROPOSED (Claude Code): any client can claim this,
 * which loosens one movement check for them; a server setting to refuse it can come later.
 */
public final class DragonbornGuest {
	private static final Set<UUID> VISITING = ConcurrentHashMap.newKeySet();

	private DragonbornGuest() {}

	public static void set(UUID player, boolean visiting) {
		if (visiting) VISITING.add(player);
		else VISITING.remove(player);
	}

	public static boolean isVisiting(UUID player) {
		return VISITING.contains(player);
	}
}
