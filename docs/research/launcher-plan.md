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

## Character screen layout (owner's request November 23, 2026; built November 24, hub 0.3.2; PASSED, owner: "looks amazing")

Owner, after the L2a test: "I want the choose your character screen to look different, plan first we will build later.
Im imagining something more like an mmo character selection screen ... ours will stay our style and not use any 3d. this
scales better for when we add another game its character can be added as another circle ... when you click on the
circle of your character then we can display your saves/worlds to choose from in the middle ... each different
character circle can be represented by a small design inspired by the game it is from." The reference was an MMO's
race-selection screen (circles in columns on both sides, the chosen one ringed in yellow, Back and the next step at the
bottom corners).

Owner's correction the same day: "rather than each game gets a group of circles i want each circle to represent its own
game when you click on it then you see the saves/worlds. I like your circle styles ideas, but no heads just pixil art for
that part. when you click on it we can show more images like saves and character."

DECIDED (owner): **one circle per game** (not per character); each circle is pixel art in a design inspired by its game,
with no heads or faces; clicking a circle shows that game's characters and their saves or worlds, with pictures; our
8-bit style, no 3D; the circle styles below. The rest is PROPOSED.

```
 CHOOSE YOUR CHARACTER
                    +---------------------------------------------+
   ( SKYRIM )       | DRAGONBORNS                                 |      ( MINECRAFT )
   stone ring       |  [picture] LIGHTSONG   [picture] TEST  [ + ]|      blocky ring
                    |  ------------------------------------------ |
   ( game 3 )       |  LIGHTSONG, LEVEL 12, WHITERUN              |      ( game 4 )
                    |  [save pic] [save pic] [save pic] [save pic] |
                    |  DRAGONSREACH  WHITERUN   TAMRIEL   ...      |
                    +---------------------------------------------+
 [< BACK]                                                               [PLAY >]
```

1. **Game circles on the two sides,** large (about 160 pixels), one per game, with the game's name under it: the first
   game on the left, the second on the right, a third under the first, a fourth under the second (the reference's
   balance). The chosen game's circle gets a thick yellow ring.
2. **The circle art** (original pixel art drawn in code; no logos, official art, heads or faces):
   - Skyrim: a carved grey stone ring with small notches and a pale blue glow; inside, a pixel scene in that spirit
     (for example snowy mountains under a cold sky).
   - Minecraft: a stepped, blocky ring drawn from square pixels, grass green on top and earth brown below; inside, a
     blocky pixel landscape.
   - A later game brings its own circle art and colours with its launcher adapter (`protocol/launcher-adapter.md`).
3. **Clicking a game's circle** fills the middle with pictures:
   - Top row: that game's characters as picture cards with their names (Skyrim: each Dragonborn; Minecraft: Steve, one
     per account), plus a **+ card** to make a new one (replaces NEW DRAGONBORN and NEW WORLD). The last played is picked.
   - Below: the picked character's facts (level and place, or number of worlds) and their saves or worlds as a row of
     picture cards, newest first and already picked (Skyrim: the save's own picture, place and date; Minecraft: the
     world's icon, name and date); it scrolls when there are many.
4. **Bottom corners:** BACK on the left, PLAY on the right, as now. The screen opens with the last played game chosen.
5. **The character picture** on a character card (sample first, principle 14; read at runtime from the player's files):
   Steve: his skin's face, big and pixel sharp (not built yet: his newest world's icon for now; the account's skin comes with Prism Launcher, L4); Dragonborn: their newest save's picture (DECIDED), later perhaps a portrait
   drawn by the importer from their own model. The no-heads rule is for the game circles.

Dragonborn character picture: their newest save's picture for now (DECIDED, owner, November 23: "we'll do newest
save for now"); a portrait made by the importer stays a later option.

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
- **L3 plan (PROPOSED, Claude Code, November 24, 2026; questions for the owner below).** Master design section 5, phase 1
  (DECIDED): no central server; the host's launcher runs the session and friends join by IP address (invite codes need
  the rendezvous service, phase 2, later). Split into:
  - **L3a. Find World screen and the session.** After the character screen: HOST (start a session; the screen shows the
    address friends type) or JOIN (type a friend's address). The joining launcher connects to the host's launcher on the
    home network and gets the session's worlds and their server addresses (a new small "session" message set, written
    into `protocol/`). On one PC the player joins their own session at 127.0.0.1.
  - **L3b. Skyrim connects by itself** to the session's Skyrim Together server (method: question A). Built November 25
    (our `--connect` build, `third_party/skyrim-together.md`).
  - **L3c. Minecraft joins by itself**: the host's world is served to the network (question B); joiners start Minecraft
    with its own quick-play option `--quickPlayMultiplayer <address>`. Minecraft's Multiplayer button is hidden. Built
    November 25 (launcher 0.4.2, mod 0.3.6; bridge messages `share` and `shared`); checked by Claude with two test clients on
    one PC (the second joined the first's world).
  - **L3d. Hide Skyrim Together's connect screen; home-network test** with a second PC, then prototype 3's two-player
    test when a friend can join. Hiding built November 25 (our Skyrim Together build, its menu rebuilt too;
    `third_party/skyrim-together.md`): with `--connect`, Connect and Disconnect are hidden until that connection gives up or ends.
- **Skyrim Together's connecting, from its source (master branch, read November 24, 2026):** the menu's Connect button
  sends a "connect" event (host, port, password) from its web interface to `OverlayClient::ProcessConnectMessage`, which
  queues `World::Get().GetTransport().Connect("ip:port")` (port 10578 by default). Its launcher reads only `-r` and
  `--exePath`; the client reads no command line, setting or environment variable, and exports nothing a plugin could call
  (UNVERIFIED for its console-command and Papyrus services, not read). The player's name sent to the server is the
  character's own name. Licence GPLv3 or later (its launcher part LGPLv2).
- **L3. Find World: host and join** on one PC, then a home network. Skyrim's automatic connect (see above); the games' own
  multiplayer menus hidden; prototype 3's two-player test when a friend can join.
  **Answers (DECIDED, owner, November 24, 2026: "A1. B LAN, I think IP is a good sollution no need for invite codes"):**
  A1, B1 (Open to LAN), C (IP address, no invite codes). Earlier questions, kept for the record:
  - A. How Skyrim connects by itself: (1, recommended) a small `--connect <address>` option added to Skyrim Together in
    our own copy of its source (GPL allows it), offered to its project so it can become part of Skyrim Together itself;
    the cleanest and most robust, but we must build Skyrim Together ourselves and, until they accept it, players use our
    build. (2) Change Skyrim Together's installed interface files on the player's PC so its menu connects by itself
    when the launcher asks; no rebuild, but every Skyrim Together update can undo or break it. (3) Our plugin calls
    Skyrim Together's connect function by finding it in memory; no rebuild, but the most fragile.
  - B. Minecraft hosting in L3: (1, recommended) our mod opens the host's world to the network itself (Minecraft's own
    "Open to LAN", on a fixed port), enough for testing now; the dedicated Minecraft server started on demand stays in
    L4. (2) Build the dedicated server now.
  - C. Joining in L3 by typing the host's IP address (recommended; invite codes come with the rendezvous service, phase 2).
- **L4 plan (PROPOSED, Claude Code, November 25, 2026; questions for the owner below).** Two parts:
  - **L4a. Minecraft through Prism Launcher.** Our launcher finds Prism Launcher (or offers to install it; L6 automates
    that), makes a Prism instance "Ready Player-2" (Minecraft 26.3, Fabric Loader, Fabric API, Iris, Sodium and our mod)
    by importing an instance folder it writes (`-I`), and starts it with `prismlauncher -l <instance> -w <world>` (own
    world), `-s <address>` (a session's world) and `-a <profile>` (which account). Prism's window stays hidden unless
    `--show-window` (from its source, read November 25, 2026: UNVERIFIED in use). The player signs in to Microsoft once in
    Prism. The Gradle test client stays as a developer option in Settings.
  - **L4b. A Minecraft server started on demand (dropped by the owner, see below).** A Fabric dedicated server with our mod, started by the host's launcher,
    so the Minecraft world stays open while the host is in Skyrim (Open to LAN, L3c, needs the host inside that world).
    Minecraft's server file is downloaded from Mojang on the host's PC, never redistributed (Fabric's server launcher does
    this). Stops when the session ends.
  - Prism's command-line options (its source, `launcher/Application.cpp`, develop branch, read November 25): `-l/--launch
    <instance>`, `-s/--server <address>`, `-w/--world <world>`, `-a/--profile <name>`, `-o/--offline <name>`, `-I/--import
    <path or url>`, `-d/--dir <folder>`, `--show-window`, `--alive`; a second call is passed to a Prism already running.
  - **Owner's answers (DECIDED, November 25, 2026):** no server on demand (L4b dropped): sessions follow the host. A
    joiner joins the world the host is in now; when the host travels, everybody travels; a player who leaves by themselves
    becomes host of the world they go to. Only two games per player. Real Minecraft accounts (the account check stays on;
    `WorldShare` already turns it off in the development setup only). The host's picked world is shared. A second PC is
    available for the home-network test. Details below.
  - **More answers (DECIDED, owner, November 25, 2026):** (1) each Dragonborn has one Minecraft world of his own, made
    the first time he travels to Minecraft and kept after that (replaces the test shortcut of visiting Steve's picked
    world). (2) A friend's Steve in the host's world has that world's inventory for now; the cross-world inventory comes
    later. (3) Owning every game in Ready Player-2 is a requirement. (4) When a player leaves for another world by
    themselves, the rest of the group stays with the host; any of them may leave too, to that player's world or anywhere
    else as their own host. (5) No backups before sharing a world.
- **L4. Minecraft for real players** through Prism Launcher (L4a built November 25, launcher 0.5.0); the server on demand was dropped (owner); group travel follows.
- **L4b plan: group travel (PROPOSED, Claude Code, November 28, 2026; follows the owner's DECIDED rules above).** Each
  player runs two games: the home game, always, and the one being visited. Steps:
  - **L4b-1. The session follows the host. BUILT (launcher 0.7.0):** the session carries the game the host is in
    (`host_world`, session protocol 0.2); the host's launcher updates it on every trip; a joiner's launcher follows: it
    starts that game in the host's world if it is not running (Minecraft: once the host's world is open), waits until the
    player can move there, then makes the same trip. A joiner also goes straight to where the host is when joining.
    Checked by Claude on one PC without games (`--host local --run "where minecraft"` and `--instance 2 --join 127.0.0.1`).
    The game part needs two PCs.
  - **L4b-2. Start on travel, and the Dragonborn's own Minecraft world.** A trip to a game that is not running starts it
    first (today a trip needs both games running: "START on the other card"). The Dragonborn's world is made the first
    time he travels to Minecraft and kept (DECIDED, November 25); until then he visits Steve's picked world.
    **BUILT (launcher 0.7.1, mod 0.3.7):** a trip to a game that is not running starts it, waits for "ready", then runs
    (the hub's portal handling no longer blocks the game's messages while it waits). A Dragonborn going to Minecraft
    gets his own world, folder `RP2 <name> <6-letter tag from his character id>`, shown as "<name>'s world": the
    launcher sends `start` with `world`, and our mod opens it at the title screen or makes it first (Minecraft's own
    `createFreshLevel`, survival, normal, random seed). Checked by Claude through Prism: made in 23 s, opened again in
    15 s. Steve into Skyrim answers "comes in L4b-4".
  - **L4b-3. Minecraft changes worlds by itself:** a bridge message that makes our mod leave its world and join the host's
    (today a joiner's Minecraft already in its own world must be closed first). **BUILT (launcher 0.7.2, mod 0.3.8):**
    bridge `join` (`WorldJoin.java`: Minecraft's own "Save and Quit", then quick-play's connect). Checked by Claude: the
    world saved and left, the connection tried (to an empty address on purpose: Minecraft's own error screen, no crash).
  - **L4b-4. Steve follows into Skyrim:** Skyrim must load a save before Skyrim Together can connect; which save is the
    owner's question below. **BUILT (launcher 0.8.2, plugin 1.0.14, our Skyrim Together build with `--go-to-leader`):**
    the first visit's bridge `start` carries `visitor`: our plugin runs `coc Riverwood` from the main menu (a new game
    without the opening), names the player "RP2 Visitor" (the character screen hides that name), saves `RP2_Visitor`;
    later visits load it. Skyrim Together connects to the host's server as before and then teleports to the party
    leader. Builds only; needs the owner's two-PC test. Known gap: other players see the visitor's own Skyrim body, not
    Steve (Steve is drawn only on the visitor's own PC until avatars go through our coordinator).
  - **L4b-5. Leaving alone:** a player who travels by themselves leaves the group and hosts the world they go to.
    **BUILT (launcher 0.7.2):** after a trip that was not following the host, a joiner's launcher leaves the session and
    hosts its own there (checked on one PC: the host saw the joiner leave). Known gap: a Minecraft still in the old
    host's world is not moved to the player's own world yet.
  - **Owner's answers (DECIDED, November 28, 2026): (1) a hidden visitor character, (2) survival, normal, random seed.** Were: (1) Steve's Skyrim save for visits: (a, recommended) the launcher makes a hidden
    "visitor" Skyrim character the first time (our plugin starts a new game, skips the opening, saves); (b) Steve's Skyrim
    loads the player's newest Dragonborn save, who stays hidden; (c) Steve players wait in Minecraft. (2) The Dragonborn's
    own Minecraft world: survival, normal difficulty, random seed, named after him (recommended)?
- **L6 findings (Claude Code, November 25, 2026; owner's aim: install in as few steps as possible).**
  - **Prism Launcher can be shipped with Ready Player-2.** Its README: "All launcher code is available under the
    GPL-3.0-only license" and "You are free to fork, redistribute and provide custom builds as long as you follow the
    terms of the license"; the extra courtesy rules apply only to changed code. An official portable build exists
    (`PrismLauncher-Windows-MSVC-Portable-11.1.1.zip`, 19.5 MB, SHA-256 ab35a770...). Shipping it means including its
    licence and third-party notices (COPYING.md: Qt LGPLv3 and others) and pointing to its source. In portable mode its
    data stays in its own folder (`portable.txt`; `Prism.cs` already handles that). Open point: the README does not say
    whether its built-in Microsoft sign-in key may be shipped inside another program; it invites questions as an issue
    on its GitHub (asking is the owner's call).
  - **Address Library for SKSE Plugins can be shipped unchanged, crediting meh321** (its Nexus permissions, read by the
    owner November 25: "You can upload this file to other sites but you must credit me as the creator of the file";
    changing it needs permission; `third_party/address-library.md`). Earlier note: its Nexus page refuses automated reading,
    so its "Permissions and credits" were not read; its author's GitHub database repo has no licence (default copyright:
    no reuse). It cannot be dropped: our plugin (11 places, plus CommonLibSSE-NG inside) and Skyrim Together (its
    `VersionDb`, "Failed to load Skyrim Address Library") both read it. Options: ship it if its permissions allow; ask
    its author (meh321) for permission; otherwise one click by the player on Nexus.
  - **SKSE may not be shipped.** Its readme (skse.silverlock.org/skse64_readme.txt, 2.2.6): "please provide a link to
    the main SKSE website ... instead of packaging it with your mod install"; rehosting: "No ... Exceptions may be given
    ... contact us". Its site no longer lists the 1.6.1170 build, but the file is still there
    (`https://skse.silverlock.org/beta/skse64_2_02_06.7z`, 751,136 bytes, checked November 26), so the launcher can
    download it from SKSE's own site on the player's PC (not rehosting; it may disappear, so keep the fallback "open
    SKSE's page"). Note for the owner: SKSE's source licence (`skse64_license.txt`) explicitly bars the Skyrim Together
    team from using SKSE's source files; it does not mention other projects (we use CommonLibSSE-NG, not SKSE's source).
  - **DepotDownloader** (SteamRE, GPL-2.0, can be shipped): downloads Bethesda's own 1.6.1170 files (the three depots and
    manifests in `docs/setup.md`) with the player's Steam account; sign-in by `-qr` (scan a code with the Steam phone app)
    or user name and password; `-remember-password` keeps it for later. Old manifests need the account that owns Skyrim.
- **L6 plan (PROPOSED, Claude Code, November 26, 2026; questions for the owner below).** What the player does: download
  one installer, run it, sign in to Steam once and to Microsoft once. Everything else is automatic.
  - **L6a. The player package.** `ReadyPlayer2-Setup.exe`, installing for the Windows user only (no administrator
    rights) into `%LOCALAPPDATA%\ReadyPlayer2`: the launcher and importer as self-contained .NET programs (no .NET to
    install), our Skyrim plugin, our Skyrim Together build (GPL; whole package), Address Library's 1.6.1170 files
    (credit meh321), Prism Launcher portable, DepotDownloader, FFmpeg (LGPL build, for the importer), our Minecraft mod
    and the credits and licence files. The launcher stops needing the project folder (`Game.RepoRoot`): every path comes
    from the install folder, and the batch script's work (`start-skyrim-test.cmd`) moves into the launcher. The
    development setup keeps working as it does now.
    **BUILT (launcher 0.6.0, November 26, 2026; Claude Code):** `scripts\build-package.ps1` makes
    `ReadyPlayer2-Setup-0.6.0.exe` (274 MB; 896 MB installed, mostly Skyrim Together's browser engine, FFmpeg and .NET).
    The program goes into `%LOCALAPPDATA%\ReadyPlayer2\app` (PROPOSED detail: one level below the settings, logs and
    cache, so an update or uninstall replaces only the program); Prism's data in `%LOCALAPPDATA%\ReadyPlayer2\prism`.
    Layout and paths: `hub/ReadyPlayer2.Hub/Install.cs`; shipped tools and their checksums: `third_party/package-tools.md`.
    Not yet: the Skyrim copy, SKSE and putting the Skyrim files in place (L6b), so an installed launcher can start
    Minecraft through Prism but not Skyrim yet.
  - **L6b. The setup screen.** On first start (and whenever something is missing), a checklist that fixes each line
    itself: Steam and Skyrim found (Steam's library list); the Ready Player-2 Skyrim copy made (copy of the Steam install,
    then the 1.6.1170 files through DepotDownloader, after the Steam sign-in); SKSE downloaded from its site and unpacked
    (SharpCompress, MIT, reads .7z); Address Library, our plugin and Skyrim Together put in place; Skyrim's settings
    (`bAlwaysActive`, the ContentCatalog fix) changed with a backup; Prism unpacked with its first-start settings written
    for it, then its Microsoft sign-in window shown once; the importer run (progress shown). Each line says what it does
    and what it changed.
    **L6b-1 BUILT (launcher 0.6.1, November 26, 2026; Claude Code; `hub/ReadyPlayer2.Hub/Setup.cs`):** Play checks first and
    opens SETUP when anything is missing (also Settings, SETUP). Seven lines: Steam and Skyrim, the copy (default
    `<Steam library>\ReadyPlayer2 Skyrim`, else `<drive>\ReadyPlayer2 Skyrim` when the library cannot be written; PROPOSED
    detail), Skyrim 1.6.1170 (DepotDownloader downloads the three depots in one run straight into the copy, so the player
    signs in once; QR code drawn as a picture, or name and password; Steam Guard codes typed into the screen), SKSE
    (SHA-256 checked), our files, `bAlwaysActive=1`, Prism sign-in. ContentCatalog.txt is moved aside at every Skyrim start
    instead (newer Skyrim keeps writing it). Prism's first-start settings are not written for it: the player clicks through
    its setup once. **L6b-1 PASSED (owner, November 26).**
    **L6b-2 BUILT (launcher 0.6.2):** an eighth line, YOUR GAMES SAMPLED: Minecraft 26.3's game file, libraries and Mojang's
    Java 25 are downloaded from Mojang's servers (SHA-1 checked; `MojangFiles.cs`, into `%LOCALAPPDATA%\ReadyPlayer2\minecraft-files`,
    about 225 MB), because Prism gets them only at Minecraft's first start, which comes after setup. Then the importer runs
    twice (shouts and the blocks plugin into the copy; Steve). The importer also reads Prism's layout now
    (`importer/ReadyPlayer2.Importer/MinecraftFiles.cs`). Checked by Claude in a scratch install: 90 s in all.
  - **L6c. The owner's second PC** as the first real install: every confusing moment becomes a fix. Then the home-network
    test (L3) and group travel.
  - **Owner's answers (DECIDED, November 26, 2026):** one `Setup.exe` (Inno Setup; for the Windows user only, Start
    menu and Desktop shortcut); the Skyrim copy is a full copy (about 20 GB) next to the player's Steam library, never
    shared files; the Steam sign-in offers both a QR code (Steam phone app) and name and password as the fallback.
- **CSVO option: Skyrim with the CSVO graphics modlist (owner, November 28, 2026: "lets try it"; plan PROPOSED, Claude
  Code).** CSVO (https://inthebottle.github.io/CSVO/) is a Wabbajack modlist of about 150 visual mods built on Community
  Shaders, for Skyrim 1.6.1170; about 57 GB of downloads, 82 GB installed, SSD, roughly an RTX 2060 at 1080p; licence
  CC BY-NC-SA 4.0. It runs through its own Mod Organizer 2 (MO2) instance. Findings:
  - **Never bundled:** its mods have their own authors' permissions (many forbid re-uploading) and our releases are
    public. The owner's second PC reuses this PC's Wabbajack downloads folder (copied once between the owner's own PCs),
    so Wabbajack there skips the downloads.
  - **Steam version:** this PC's Steam Skyrim is 1.7.104 (auto-updated). Current Wabbajack lists expect a clean 1.7.104
    and make their own 1.6.1170 "Stock Game" copy inside the list's folder (seen for other lists; UNVERIFIED for CSVO
    until installed). If so, the launcher can use that copy instead of the Ready Player-2 copy.
  - **MO2:** Skyrim Together allows MO2 (`bAllowMO2=true` in our server's settings). Needed in the launcher: start Skyrim
    through MO2 (MO2's command-line option for a configured executable); write the plugin list in CSVO's MO2 profile
    instead of `%LOCALAPPDATA%\Skyrim Special Edition\Plugins.txt` (Skyrim Together's plugins, `ReadyPlayer2.esl`); put our
    files (plugin, Skyrim Together, the importer's `ReadyPlayer2.esl` and Steve's blocks) into a "Ready Player-2" mod in
    that instance instead of the copy's Data folder.
  - **Multiplayer:** our server's mod check is off (`bEnableModCheck=false`), so joining works with different lists, but
    Skyrim Together warns that mismatched mods can desync: both PCs run the same CSVO version.
  - **Unknowns:** Community Shaders and our own drawing (Steve, the Dragonborn exporter, the Present hook) together;
    performance with Minecraft running as well.
  - **Install notes (November 28, owner's install of CSVO 2.3.3 into `C:\Modlists\CSVO`, Wabbajack 4.3.2.2):** it needs
    the *Skyrim Special Edition* Creation Kit (Steam app 1946180; "Skyrim Creation Kit", app 202480, is the 2011 game's
    and closes at once), run once to unpack scripts. Preflight wanted the older Rare Curios (`ccbgssse037-curios.bsa`,
    xxHash64 `DG3YZQj7xwk=`), which Bethesda no longer serves (its current one hashes `FQbA20bA5Dw=`); the Ready Player-2
    copy's Rare Curios (from Bethesda's 1.6.1170 files) is exactly that one: copied into the list's downloads folder as
    `Data_ccbgssse037-curios.bsa` and `.esl`, "I fixed it, check again" passed. The second PC needs the same.
  - **What it installed (November 28):** its own Skyrim, `C:\Modlists\CSVO\Game Root`, version 1.6.1170 with SKSE 2.2.6
    (so the launcher can start that copy, not ours); portable MO2 (`portable.txt`), profile `BottleRim`, 413 mods, 136
    plugins active, Address Library and Community Shaders included; MO2's "SKSE" program runs `Game Root\skse64_loader.exe`.
    The profile keeps its own saves and settings (`LocalSaves=true`, `LocalSettings=true`: saves in
    `profiles\BottleRim\saves`, so the character screen must read those) and already has `bAlwaysActive=1`.
    Claude prepared a mod `mods\Ready Player-2` (switched off): plugin 1.0.14, our Skyrim Together build (505 files from
    the test copy), `ReadyPlayer2.esl` with its meshes and textures; not Address Library (CSVO has it).
  - **Switched on (November 28, Claude Code, MO2 closed; each file backed up as `*.rp2-backup-20261128`):** `+Ready
    Player-2` in `profiles\BottleRim\modlist.txt` (top line, highest priority); `SkyrimTogether.esp`,
    `SkyrimTogetherQuestPatches.esp`, `ReadyPlayer2.esl` in `plugins.txt` and `loadorder.txt` before the generated
    `PG_1.esp`, `DynDOLOD.esp`, `Occlusion.esp`; `ModOrganizer.ini` programs 16 "Skyrim Together" (our build in the mod,
    `--exePath \"C:\\Modlists\\CSVO\\Game Root\\SkyrimSE.exe\"`; MO2 writes quotes as `\"`, backslashes doubled) and 17
    "Skyrim Together server" (`size=17`). With Skyrim Together's plugins always on, plain "SKSE" from MO2 now shows
    "Skyrim Together is not running!": start "Skyrim Together" instead. The second PC gets the same by copying
    `C:\Modlists\CSVO` (without `downloads`) to the same path (robocopy from `\\ODYSSEUS\Modlists`).
  - **First run with Skyrim Together (November 28, this PC): connected.** Needed on the way: our Skyrim Together build
    hooks GetModuleHandle in KernelBase (Community Shaders); Better AltTab switched off (no trampoline memory left under
    Skyrim Together); plugin 1.0.17 (trampoline at start); Community Shaders' **frame generation off**
    (`mods\SKSE Output\SKSE\Plugins\CommunityShaders\SettingsUser.json`, `frameGenerationMode 0`): it made the whole
    screen flash faintly under Skyrim Together, menus open or not (owner's test). Its menu key in CSVO is Page Up.
  - **Multiplayer worked (owner, November 28, 2026):** both PCs on CSVO through Skyrim Together, connected over the cable.
    First crash after 21 minutes (Crash Logger): access violation in Skyrim's own background loading of an actor
    (`QueuedCharacter`, function 18978), the actor Ralof (Helgen's opening) in "Wilderness" with no parent cell; neither
    our plugin nor Community Shaders in the stack. The owner started with CSVO's Quick Start, **not** `coc` (Claude Code
    first guessed `coc` wrongly). Cause unknown; likely Skyrim Together syncing an actor whose state differs between the
    two games (UNVERIFIED). Next crash: Crash Logger logs from both PCs and what was happening. Still worth checking for
    L4b-4: the hidden visitor is made with `coc Riverwood`, which skips the opening quests entirely.
  - **Copied to the second PC (November 28):** a direct network cable (2.5 Gbps, Windows' automatic `169.254.x.x`
    addresses; the "Unidentified network" made Private with `Set-NetConnectionProfile`, in an administrator PowerShell);
    a temporary local user `rp2share` for the share, as the owner signs in with a PIN (a Microsoft account's password is
    needed over the network). 98,650 files, 78.3 GB in 7 min 41 s. Five profile files MO2 saves with private
    permissions (`modlist.txt`, `loadorder.txt`, `lockedorder.txt`, `plugingroups.txt`, `archives.txt`) were refused;
    readable copies through `C:\Modlists\rp2-transfer` fixed it.
  - **Steps:** (1) owner installs CSVO with Wabbajack on this PC and starts it once through MO2; (2) hand test inside its
    MO2: our files as a mod, Skyrim Together as an executable, single player, then Steve; (3) if it works, a launcher
    Settings choice "Skyrim: Ready Player-2 copy / CSVO (MO2)"; (4) second PC: copied downloads, same CSVO, multiplayer.
  - **Step 3 BUILT (launcher 0.8.3, November 29, Claude Code; `Modlist.cs`):** Settings, SKYRIM: RP2 COPY or MODLIST
    (CHOOSE FOLDER picks the folder with `ModOrganizer.exe`; works for any portable MO2 list, not only CSVO). With a
    modlist, Play copies our newest plugin into `mods\Ready Player-2\SKSE\Plugins`, starts Skyrim Together's server from
    that mod, then `ModOrganizer.exe -p <profile> run -e -a "--exePath ... [--connect ...] [--go-to-leader]" "Skyrim Together"`
    (MO2 2.5's command line: `-a` replaces the program's arguments). The character screen reads the profile's own saves
    (`LocalSaves`), setup's copy, version, SKSE and files lines check the list instead (no fixes: the list is made with
    its own tools), the settings line reads the profile's `skyrim.ini`/`skyrimprefs.ini`, and sampling puts the blocks
    into our mod. Checked by Claude: Settings shows "READY (PROFILE BOTTLERIM)", setup all OK, the character screen shows
    CSVO's Skyman. **PASSED (owner, November 29, 2026: "skyrim booted from launcher without issue"):** hosting as
    Skyman, connected 79.7 s and READY 90.7 s after Play (Steam had to start first); Skyrim Together connected to the
    local server on attempt 1.
- **L5. Travel overlay and loading screen**, drawn inside the games (section above), then **L6. Setup and checks** (find games, make
  the Skyrim 1.6.1170 copy, install SKSE, Address Library, Skyrim Together, Fabric and our mod; warn when an update
  breaks something).
