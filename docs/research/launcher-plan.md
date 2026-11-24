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

## Character screen layout (owner's request November 23, 2026; plan, not built)

Owner, after the L2a test: "I want the choose your character screen to look different, plan first we will build later.
Im imagining something more like an mmo character selection screen ... ours will stay our style and not use any 3d. this
scales better for when we add another game its character can be added as another circle ... when you click on the
circle of your character then we can display your saves/worlds to choose from in the middle ... each different
character circle can be represented by a small design inspired by the game it is from." The reference was an MMO's
race-selection screen (circles in columns on both sides, the chosen one ringed in yellow, Back and the next step at the
bottom corners). DECIDED (owner): circles per character, saves or worlds shown after clicking one, our 8-bit style, no
3D. The rest below is PROPOSED.

```
 CHOOSE YOUR CHARACTER
 [emblem] SKYRIM                    LIGHTSONG                       MINECRAFT [emblem]
  (O) (O)                        DRAGONBORN, LEVEL 12                      (O)
  (O) (O)              +-------------------------------------+            ( + )
  (O) ( + )            | [pic] WHITERUN, DRAGONSREACH  NOV 8 |
                       | [pic] WHITERUN                NOV 8 |
                       | [pic] TAMRIEL                 NOV 8 |
                       |             ... scrolls ...          |
                       +-------------------------------------+
 [< BACK]                                                              [PLAY >]
```

1. **Games on the two sides.** Each game is a group: a small header (its emblem and name) and its characters as circles,
   two per row, as in the reference. The first game is on the left, the second on the right; a third goes under the
   first on the left, a fourth under the second on the right, and each side scrolls if it fills. A **+ circle** at the
   end of each group makes a new character (replaces NEW DRAGONBORN and NEW WORLD).
2. **Click a circle:** it gets the thick yellow ring; the middle shows that character: name, game and short facts
   (Dragonborn: level, where they are; Steve: account, number of worlds), and below them their saves or worlds as a
   list (Skyrim: newest first, with the save's picture, place and date; Minecraft: worlds with their icon and date). The
   newest is picked already; click another to pick it. Hover a circle to see its name.
3. **Bottom corners:** BACK on the left, PLAY on the right (as now). Nothing picked: the middle says "Pick a character".
4. **Each game's circle style** (original pixel art drawn in code, no logos or official art, launcher plan item 5):
   - Skyrim: a cold grey stone ring with small notches and a pale blue glow, like carved stone. 
   - Minecraft: a stepped, blocky ring (a circle drawn from square pixels), grass green on top and earth brown below.
   - A later game brings its own ring style, a header colour and an emblem, as part of its launcher adapter
     (`protocol/launcher-adapter.md`, Characters).
5. **The face inside each circle** (sample first, principle 14; read at runtime from the player's own files):
   - Steve: his real skin's face (the 8 by 8 face and hat layer from the account's skin), shown big and pixel sharp. It
     fits the 8-bit style exactly. Development: the test client's default skin.
   - Dragonborn: recommended, a portrait picture of their own face drawn once by our importer from their model (the same
     model Minecraft already shows; a flat picture, so the launcher has no 3D), redrawn when the character changes.
     Until then, a cut from their newest save's picture, which is a scene rather than a face.
6. **Sizes:** circles about 80 pixels, the chosen ring 8 pixels thick, on the 8-pixel grid the pixel font uses.

Questions for the owner before building:
- A. Dragonborn faces: the portrait from their own model (recommended) or the save picture cut to a circle?
- B. The middle: a list of saves (recommended, as above), or big cards of the newest few with a "more" button?
- C. A new game's place: alternate left and right (recommended, keeps the reference's balance), or all games on the
  left and the chosen character's details on the right?

## Which games run (DECIDED)

- Only two games ever run: your character's home game and the world you are in now. Everything else closes.
- Playing at home (the Dragonborn in Skyrim) runs only Skyrim. Another game starts only when you travel to a world in it,
  behind our own 8-bit loading screen. No pre-starting near portals, no keeping a world running after a trip.
- When hosting, each world's server starts only when someone travels there.
- **The loading screen has no set length (DECIDED, owner, November 23, 2026):** it lasts until the next game has finished
  loading and is ready to swap over, and when it ends you are in the next world, able to move around: no main menu, no
  title screen, no "press any key". Each game must therefore start straight into the world (Minecraft: open the world or
  join the server directly, as its quick-play start allows; Skyrim: our plugin loads the character's save itself instead
  of showing the main menu, then Skyrim Together connects) and say "ready" only when the player is in the world and
  controllable (world loaded, the player's body in place, the ground around him ready, no loading menu open).
- Measure real trip times early (PROPOSED: in L1, from Play to "ready", for each game), to know how long players wait.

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
  world you are in, launch in background mode, start a server, join a server, hide its own multiplayer menu, start straight into a
  world without menus, and report "ready" only when the player can move (which ends the loading screen). Written as `protocol/launcher-adapter.md` in L2.
- **Settings and characters:** small JSON files in `%LOCALAPPDATA%\ReadyPlayer2\`.

## The travel overlay: drawn inside the games (DECIDED, owner, November 23, 2026)

The launcher draws its menu and the loading screen into a picture and the game in front lays it over its own frame, as
Skyrim already does with Minecraft's HUD and Minecraft with Skyrim's menus (game criterion 11.4 item 11). Keys and mouse
reach the menu through the game. This keeps true fullscreen possible, and the game stays the front window (no background
mode, no released mouse). On travel, the game being left shows the loading screen until the next game is ready; on the
first Play, before any game runs, the launcher's own window shows it. Caveat: trips still switch between two game windows,
and in true fullscreen each switch changes the screen mode (a second or two of black; Skyrim is fragile when it loses
fullscreen), so borderless stays the recommended default and true fullscreen is a Settings option to test first.

### Earlier option: a floating window over the game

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
  **Built and PASSED November 23, 2026 (hub 0.3.0, branch `launcher-l1`; owner: "I launched both games no problems").** Choices made while
  building (DECIDED, owner, November 23: "all those test tools are good with me"): until L2's character screen, Settings picks the home game (Skyrim or Minecraft) and Skyrim Together
  on or off; each game's card on the games screen has a Start button, as a test tool while trips still need both games
  running; the hub's log and test-command box sit on the games screen (the console hub and its "RP2 1" shortcut are
  gone). The measurement is "Play pressed -> game loaded and connected to the hub" (both adapters connect at the main
  menu), written to `docs/measurements/launch-times.csv`; the real "ready" (in the world, able to move) needs the adapter
  interface and the start straight into a world, so it comes in L2.
- **L2. Characters and the launcher adapter.** The character screen (several Dragonborns by save, Steve's worlds), the
  written adapter interface, trips using the chosen character instead of J and Y. Split into three parts (PROPOSED,
  Claude Code, November 23): **L2a** the character screen (Dragonborns from Skyrim's saves, Steve and his worlds; picking
  one replaces Settings' home game), `protocol/launcher-adapter.md`, and Minecraft starting straight into the picked
  world (quick-play); built November 23, waiting for the owner's test. **L2b** Skyrim loading the picked Dragonborn's
  newest save by itself, and both games saying "ready" (in the world, able to move). **L2c** trips with the picked
  character instead of J and Y.
- **L3. Find World: host and join** on one PC, then a home network. Skyrim's automatic connect (see above); the games' own
  multiplayer menus hidden; prototype 3's two-player test when a friend can join.
- **L4. Minecraft for real players** through Prism Launcher; a Minecraft server with our mod, started on demand.
- **L5. Travel overlay and loading screen**, drawn inside the games (section above), then **L6. Setup and checks** (find games, make
  the Skyrim 1.6.1170 copy, install SKSE, Address Library, Skyrim Together, Fabric and our mod; warn when an update
  breaks something).
