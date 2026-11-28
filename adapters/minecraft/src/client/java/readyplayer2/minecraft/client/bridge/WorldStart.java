package readyplayer2.minecraft.client.bridge;

import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.screens.TitleScreen;
import net.minecraft.world.level.GameType;
import net.minecraft.world.level.LevelSettings;
import net.minecraft.world.level.WorldDataConfiguration;
import net.minecraft.world.level.levelgen.WorldOptions;
import net.minecraft.world.level.levelgen.presets.WorldPresets;
import readyplayer2.minecraft.ReadyPlayer2;

/**
 * Launcher L4b-2: opens a world the launcher names, making it first if it does not exist yet (bridge message
 * {"type":"start","world":"folder","name":"shown name"}). First use: the Dragonborn's own Minecraft world, made the first
 * time he travels to Minecraft and kept after that; survival, normal difficulty, a random seed (DECIDED, owner,
 * November 28, 2026). Minecraft's quick-play option can only open worlds that exist, so the launcher starts Minecraft at
 * its title screen and sends this instead.
 * Made the way Minecraft's own world screens make one (WorldOpenFlows.createFreshLevel, as its debug "recreate" button
 * does), so the world is an ordinary single-player world the player can also open from Minecraft's world list.
 */
public final class WorldStart {
	private static volatile String wantedFolder;
	private static volatile String wantedName;

	private WorldStart() {}

	/** Remembers the world; it opens on the next tick at the title screen. */
	public static void want(String folder, String name) {
		if (folder == null || folder.isBlank()) return;
		wantedFolder = folder;
		wantedName = name == null || name.isBlank() ? folder : name;
		ReadyPlayer2.LOGGER.info("Bridge: start in the world '{}' ({}) once the title screen is up", wantedFolder, wantedName);
	}

	/** Each client tick: once the title screen shows (and no world is open), open or make the wanted world. */
	public static void endTick(Minecraft client) {
		String folder = wantedFolder;
		if (folder == null || client.level != null || !(client.gui.screen() instanceof TitleScreen title)) return;
		wantedFolder = null;
		String name = wantedName;
		try {
			if (client.getLevelSource().levelExists(folder)) {
				ReadyPlayer2.LOGGER.info("Bridge: opening the world '{}'", folder);
				client.createWorldOpenFlows().openWorld(folder, () -> client.gui.setScreen(new TitleScreen()));
			} else {
				ReadyPlayer2.LOGGER.info("Bridge: making the new world '{}' ({}): survival, normal, random seed", folder, name);
				LevelSettings settings = new LevelSettings(name, GameType.SURVIVAL, LevelSettings.DifficultySettings.DEFAULT,
						false, WorldDataConfiguration.DEFAULT);
				client.createWorldOpenFlows().createFreshLevel(folder, settings, WorldOptions.defaultWithRandomSeed(),
						WorldPresets::createNormalWorldDimensions, title);
			}
		} catch (RuntimeException e) {
			ReadyPlayer2.LOGGER.error("Bridge: could not open or make the world '{}'", folder, e);
		}
	}
}
