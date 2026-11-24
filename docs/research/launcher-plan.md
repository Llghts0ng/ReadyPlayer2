# The Ready Player-2 launcher: plan

November 23, 2026. Owner's request: "lets build the single launcher, we will plan before starting anything". Decisions
from the owner's claude.ai discussion the same day are marked DECIDED (master design 4.1, principle 18, 4.4 item 1e,
O24, decision log); the rest is PROPOSED. Nothing is built yet.

## What it replaces

Today a test session takes three Desktop shortcuts started in order (RP2 1 hub, RP2 2 Minecraft test client, RP2 3 or 3T
Skyrim test copy), a Skyrim Together connect by hand (Right Ctrl, 127.0.0.1), and test keys to pick who you are (J sends
the Dragonborn into Minecraft, Y shows Steve in Skyrim). The launcher replaces all of it.

## What the player sees (DECIDED)

1. **Main screen:** Play and Settings. Settings holds anything needed now or later (for example the overlay key).
2. **Play** opens the character screen: characters from every supported game. Pick one or create one. Characters change
   only here, never mid-game.
   - Skyrim: several Dragonborns, each with its own saves.
   - Minecraft: one Steve per Minecraft account; his "saves" are several worlds.
3. **Find World:** host your own world, or join a friend's. All multiplayer connecting happens here, never in a game: the
   games' own multiplayer menus are hidden or disabled (Minecraft's Multiplayer button, Skyrim Together's connect screen).
4. **Travel** between worlds through our own overlay, shown over whatever game you are in; in-world portals become an
   optional extra a game may add later.
5. **Look:** a colorful 8-bit arcade style. Original pixel art only (no game logos or official art), an open-licensed pixel
   font (for example Press Start 2P, SIL Open Font License), small text kept readable.

## Which games run (DECIDED)

- Only two games ever run: your character's home game and the world you are in now. Everything else closes.
- Playing at home (the Dragonborn in Skyrim) runs only Skyrim. Another game starts only when you travel to a world in it,
  behind our own 8-bit loading screen. No pre-starting near portals, no keeping a world running after a trip.
- When hosting, each world's server starts only when someone travels there.
- Measure real trip times early, so the loading screen's length is known (PROPOSED: in L1, from Play to playable, for each
  game).

## How it is built

- **One .NET program (PROPOSED):** the hub (bridge, trips, game windows) and the importer are already C#; the launcher
  window is added to the same program.
- **Window: Avalonia UI (DECIDED).** MIT licence; it draws its own controls, which the arcade look needs.
- **Minecraft for real players: Prism Launcher (DECIDED),** GPLv3, already approved by Microsoft for Minecraft sign-in. Our
  launcher drives it in the background, so after the first sign-in players see only our launcher. Its command-line
  options for starting an instance and joining a server are to be confirmed before L4. During development the launcher
  keeps starting Fabric's test client.
- **Skyrim:** started as RP2 3 and 3T do now. Automatic connecting is **required** (all connecting from the launcher), and
  Skyrim Together has no option for it (checked in its source; its launcher takes only `--exePath` and `-r`). Preferred:
  add a small `--connect address` option to Skyrim Together and offer it to its project (GPLv3); fallback: our plugin
  asks its interface to connect. Decided at L3.
- **Launcher adapter per game (DECIDED that it exists; contents PROPOSED):** a written interface each game implements, so
  a third game plugs straight in: list characters, create a character, how the game stores a character, launch as the
  world you are in, launch in background mode, start a server, join a server, hide its own multiplayer menu, and report
  ready (for the loading screen). Written as `protocol/launcher-adapter.md` in L2.
- **Settings and characters:** small JSON files in `%LOCALAPPDATA%\ReadyPlayer2\`.

## The travel overlay: does a floating window work over both games?

Proposed build: one launcher-owned window placed over the game, which also shows the loading screen. Answer to the
owner's question ("tell me if a floating window won't work with either game"): **it works with both, with four
conditions; none is a blocker.**

1. **Borderless window, not exclusive fullscreen.** A window cannot reliably show over a game in exclusive fullscreen.
   Skyrim has a borderless setting (in its ini files), which the launcher can set in the test copy. Minecraft has no
   borderless mode of its own (F11 is exclusive fullscreen); our mod can make its window borderless and screen-sized.
   Added to the game criteria (master design 11.4 item 14, PROPOSED).
2. **Focus.** When the overlay takes the keyboard, the game is no longer the front window. Our Skyrim plugin then switches
   on background mode (sound off, 10 frames a second), and Minecraft may pause. Both adapters must treat "our launcher
   in front" as still in front. This is small work, and needed in both.
3. **The mouse.** Both games capture and hide the mouse. When the overlay opens, the launcher tells the game's adapter
   (over the bridge) to release it, and to take it back when the overlay closes.
4. **The overlay key.** A key the launcher catches anywhere also still reaches the game (both read the keyboard
   directly), so it must be a key no game uses. Configurable in Settings (principle 20).

Fallback if a window over the game ever fails (for example with some graphics settings): draw the overlay inside the
game, as we already do both ways (Minecraft's HUD over Skyrim, Skyrim's menus over Minecraft). More work per game.

## Steps (each built, tested by the owner, committed)

- **L1. Window and Play (development setup).** The Avalonia window around today's hub, in the arcade style; Settings;
  Play starts only the home game (development: the test copy or the test client), with Skyrim Together's server where
  needed; game status; one "Ready Player-2" Desktop shortcut; trip-time measurement.
- **L2. Characters and the launcher adapter.** The character screen (several Dragonborns by save, Steve's worlds), the
  written adapter interface, trips using the chosen character instead of J and Y.
- **L3. Find World: host and join** on one PC, then a home network. Skyrim's automatic connect (see above); the games' own
  multiplayer menus hidden; prototype 3's two-player test when a friend can join.
- **L4. Minecraft for real players** through Prism Launcher; a Minecraft server with our mod, started on demand.
- **L5. Travel overlay and loading screen** (the four conditions above), then **L6. Setup and checks** (find games, make
  the Skyrim 1.6.1170 copy, install SKSE, Address Library, Skyrim Together, Fabric and our mod; warn when an update
  breaks something).
