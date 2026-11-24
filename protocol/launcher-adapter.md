# Launcher adapter, version 0.1

What every supported game must do for the launcher, so that a third game plugs straight in (launcher plan,
`docs/research/launcher-plan.md`, "How it is built"). That this interface exists is DECIDED (owner, November 23, 2026);
its contents are PROPOSED. Written in step L2a; each part says which step builds it and how Skyrim and Minecraft do it.

Each part has two sides: what the **launcher** does (in `hub/ReadyPlayer2.Hub`, one small class per game), and what
the **game's adapter** does (the Fabric mod, the SKSE plugin). The two talk over the bridge (`bridge.md`) once the game
runs; before that, the launcher only reads files and passes start options.

## 1. Characters (L2a, built)

| | Skyrim | Minecraft |
| --- | --- | --- |
| A character is | a Dragonborn: every save with the same character id | Steve: one per Minecraft account |
| Its "saves" are | save files (`.ess`) | worlds |
| Found by the launcher in | `Documents\My Games\Skyrim Special Edition\Saves`: the id is in each file name, name, level, place and a picture in the save's header | the account's `saves` folder (development: `adapters/minecraft/run/saves`); a picture from the world's `icon.png` |
| Play continues | the newest save | the world picked on his card (default: the newest) |

The launcher reads these files itself, at runtime, from the player's own install; nothing is copied or kept.
Characters are fixed for the session (master design 4.4 item 1e): they change only on the character screen.

## 2. Create a character (L2a: by hand; automatic later)

- Skyrim: a new game. L2a starts Skyrim at its menu and the player picks New; later the plugin starts the new game.
- Minecraft: a new world. L2a starts Minecraft at its title screen; later the launcher asks for a name and seed and the
  mod creates the world (Minecraft's quick-play cannot create one).

## 3. Start straight into the world (L2a for Minecraft, L2b for Skyrim; built)

No main menu, title screen or "press any key" (launcher plan, loading screen DECIDED).
- Minecraft: Minecraft's own quick-play option, `--quickPlaySingleplayer <world folder>` (a server later:
  `--quickPlayMultiplayer <address>`). Development passes it through Gradle: `runClient "--args=--quickPlaySingleplayer
  '<world>'"`. With Prism Launcher (L4) its own options for starting an instance in a world (to be confirmed).
- Skyrim (L2b): the hub sends `start` with the save name right after `welcome` (`bridge.md`); the plugin keeps it and,
  1.5 seconds after the main menu opens, loads it with Skyrim's save manager (`src/LauncherStart.cpp`). The main menu
  still shows for a moment; hiding it belongs to the loading screen (L5).

## 4. Ready (L2b; built)

The game says `ready` over the bridge only when the player is in the world and can move: the world loaded, the player's
body in place, the ground around them loaded, no loading screen or menu open. This ends the loading screen (L5) and is
what the launcher's trip-time measurement ends on.
- Minecraft (`bridge/ReadySignal.java`): a player and level exist, no screen is open, and the chunk under the player is
  loaded. Checked November 24: ready 3 seconds after joining the world.
- Skyrim (`LauncherStart.cpp`): after a load or a new game, no loading or main menu is open, the player's 3D is loaded,
  and their cell is attached.

## 5. Launch as the world you are in, or in background mode (L2c built; L5)

The game being visited starts with the visiting character (no J or Y test keys): the launcher passes who is coming.
L2c: every `trip` leg carries `character` (`dragonborn` or `steve`, from the character screen; `bridge.md`). Skyrim,
leaving with the Dragonborn, takes him onto Minecraft's terrain (as J does) and back on arrival; with Steve arriving, it
shows him in place of its own character (as Y does), and on leaving hides him and parks its character in the holding
cell. The hub also sends `traveller` when a game connects and when the character changes: a game prepares the
traveller's body **before any world opens** (owner, November 24, 2026: the change must happen before loading finishes,
or the world appears before the character). Minecraft loads the Dragonborn's body at its title screen, its player wears
it from the moment a world opens, and its `ready` waits for that. Background mode covers Steve's trips. Until Find World (L3), the other game's START button opens the last picked Skyrim save or Steve's picked world.
Background mode (sound off, low frame rate) is what our Skyrim plugin already does when it is not the front window.

## 6. Servers and joining (L3, L4)

Start a server for a world, join one by address, and hide the game's own multiplayer menus (Minecraft's Multiplayer
button, Skyrim Together's connect screen). All connecting happens in the launcher.

## Open points

- Where a real player's Minecraft worlds are once Prism Launcher runs the game (its instance folder): L4.
- Skyrim saves from other setups (Mod Organizer profiles, a moved save folder set by `sLocalSavePath` in Skyrim.ini) are
  not found yet.
- Two Dragonborns with the same name: shown separately (different character ids), told apart by level and place.
