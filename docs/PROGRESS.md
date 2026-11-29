# Progress

The live state of the project: read in full at the start of every session. Keep it under about 150 lines. When a step
is finished, update "Now", "Open tasks" and "Tests waiting", and add a 3 to 5 line entry at the top of "Sessions" in
`docs/history/<year>-<month>.md` (what was done, what is broken, what is next). Finished items leave this file: they live
in the history file and in `git log`. Decisions go in `MASTER_DESIGN.md`. How to build and check: `docs/dev-notes.md`.

## Now

**The launcher** (owner, November 23: "lets build the single launcher, we will plan before starting anything").
- Plan: `docs/research/launcher-plan.md` (decisions DECIDED by the owner, November 23: Play and Settings, character
  screen, Find World, all connecting from the launcher, only two games and start on travel, travel overlay drawn inside
  the games, 8-bit look, Avalonia, Prism Launcher; O24 resolved).
- **L1 PASSED (owner, November 23: "I launched both games no problems"; hub 0.3.0, branch `launcher-l1`):** the launcher
  window runs the hub; Play starts the home game set in Settings; shortcut "Ready Player-2" replaced "RP2 1 - Hub". Play to
  connected (main menu): Skyrim with Skyrim Together 16.3 s, Minecraft test client 15.8 s
  (`docs/measurements/launch-times.csv`). The L1 test tools are DECIDED (owner, November 23). Merged into `main`.
- **L2a PASSED (owner, November 23: "Test passed"; hub 0.3.1, branch `launcher-l2`; L2 done):** Play opens
  the character screen (Dragonborns from Skyrim's saves, Steve and his worlds); Play As starts that game, Minecraft
  straight into the picked world. Settings' home game is gone. Adapter interface: `protocol/launcher-adapter.md`
  (PROPOSED). **Redesign PASSED (owner, November 24: "looks amazing"; hub 0.3.2):** an MMO-style selection screen, one
  pixel-art circle per game, characters and saves as picture cards (launcher plan, "Character screen layout"). **L2b PASSED (owner, November 24: "It worked"; hub 0.3.3, plugin 1.0.10, mod 0.3.1):** Skyrim's plugin loads the picked save by itself
  (bridge message `start`); both games send `ready` when the player can move, and the launcher shows READY and records
  Play to ready (Skyrim with Skyrim Together: 42.8 s to connected, 51.0 s to ready). **L2c TESTED (owner, November 24; hub 0.3.4, plugin 1.0.11, mod 0.3.2):** trips
  carry the picked character; Skyrim does J (Dragonborn leaving) or Y (Steve arriving) by itself; the other game's START
  opens a world straight away. Fixed after the test: Minecraft takes the mouse itself when a trip arrives (it needed a
  click; mod 0.3.2; PASSED, owner: "fixed"). The Dragonborn's body now goes on in Minecraft by itself before "ready"
  (bridge message `traveller`; launcher 0.3.5, mod 0.3.3; PASSED, owner, November 24). **L2 is finished.** **Merged into `main` (owner, November 24).** **L3 (Find World) planned (Claude Code working on it, branch `launcher-l3`):** split into L3a to L3d (launcher plan, "L3 plan"); A1 (our `--connect` option in Skyrim Together), B Open to LAN, C IP address DECIDED (owner, November 24). **L3a BUILT (launcher 0.4.0):** PLAY AS opens Find World: HOST (shows this PC's address) or JOIN (type a friend's); launchers link over port 47683 (`protocol/session.md`); your name in a session is in Settings. Checked by Claude with two launchers on one PC; the owner's log shows HOST working (November 24). **L3b PASSED (owner, November 25: "it worked"; launcher 0.4.1):** our Skyrim Together build with `--connect` (`third_party/skyrim-together.md`, patch in `third_party/`) is installed in the test copy (original kept); hosting connects Skyrim to this PC's server (its log: connected on attempt 1), joining to the host's (no local server then; needs a second PC to try). **L3c BUILT (launcher 0.4.2, mod 0.3.6):** while hosting, Minecraft opens the world you are in to the session by itself (port 25565, like Open to LAN; bridge messages `share`/`shared`); a joiner's Minecraft goes straight into the host's world (quick-play) under your session name; the title screen's Multiplayer button is hidden. Checked by Claude on one PC: a second test client joined the first's world. **Hosting PASSED (owner, November 25: "it worked"; chat line and launcher log both show the world open; Multiplayer button gone, owner: "yes").** Joining from a second PC: with L3d. **L3d hiding BUILT (our Skyrim Together build and menu, `third_party/skyrim-together.md`):** started by the launcher (`--connect`), its menu (Right Ctrl or F2) has no Connect or Disconnect; they come back if that connection gives up or ends. **PASSED (owner, November 25: "looks good"; Skyrim Together log 17:18: our build, connected on attempt 1).** The home-network part of L3d: the owner has a second PC (set it up with `docs/setup.md`). **L4 plan:** sessions follow the host, no server on demand, real accounts (DECIDED, owner, November 25; launcher plan "L4 plan"); the owner's answers on the Dragonborn's own Minecraft world, inventories, owning all games, leaving the group and backups are in the plan (DECIDED). **L4a in progress (launcher 0.5.0):** Prism Launcher 11.1.1 installed with winget (for this Windows user); the launcher makes a Prism instance "ReadyPlayer2" (Minecraft 26.3, Fabric 0.20.1, Fabric API, Sodium, Iris downloaded and SHA-1 checked, our mod from `buildibs`) and starts it with `--launch`/`--world`/`--server`; Settings: PRISM or TEST CLIENT. Prism set up and signed in by the owner; Claude's check: Minecraft through Prism with the owner's account, our mod 0.3.6 and Java 25 (first start 135 s with downloads, then 7.2 s to connected). **PASSED (owner, November 25: "it all worked"; straight into "New World", ready 13.9 s after Play).** Next: **L6 (easy install) moved ahead of group travel** (owner, November 25: the second PC waits for an install with as few steps as possible; "before moving this to L6 check if we can share address library"). Prism Launcher and Address Library can both be shipped (launcher plan, "L6 findings"; `third_party/prism-launcher.md`, `third_party/address-library.md`). **L6 planned** (launcher plan, "L6 plan"; owner's answers DECIDED November 26: one Setup.exe, full Skyrim copy, Steam sign-in by QR code or password). **L6a BUILT (launcher 0.6.0, branch `launcher-l6`; Claude Code):** `scripts\build-package.ps1` makes `Tools\package\ReadyPlayer2-Setup-0.6.0.exe` (274 MB; launcher plan "L6 plan"); the launcher works installed or in the project (`Install.cs`) and starts Skyrim itself (`SkyrimStart.cs`, no batch script). Checked by Claude: install into a scratch folder, installed launcher opens the packaged Prism, clean uninstall. **PASSED (owner, November 26: "all worked").** **L6b-1 BUILT (launcher 0.6.1; `Setup.cs`):** Play checks first and opens SETUP when something is missing: seven self-fixing lines (copy, Skyrim 1.6.1170 by Steam sign-in with QR code or password, SKSE, our files, bAlwaysActive, Prism sign-in); checked by Claude with a stand-in Skyrim folder (a real Steam download not yet tried). **PASSED (owner, November 26).** **L6b-2 BUILT (launcher 0.6.2):** an eighth line samples the player's games (Minecraft's files and Java from Mojang first, then the importer; checked by Claude in a scratch install, 90 s). **L6b is finished.** L6c (second PC) in progress with the owner. **L4b-1 BUILT (launcher 0.7.0, Claude Code, branch `launcher-l6`):** group travel starts: the session knows which game the host is in and joiners follow by themselves (launcher plan, "L4b plan"; session protocol 0.2).  Owner's answers DECIDED (November 28): Steve's visits load a hidden visitor character; the Dragonborn's world is survival, normal, random seed. **L4b-2 BUILT (launcher 0.7.1, mod 0.3.7):** a trip to a game that is not running starts it first; the Dragonborn gets his own Minecraft world on his first trip (checked by Claude through Prism). **L4b-3 and L4b-5 BUILT (launcher 0.7.2, mod 0.3.8):** a joiner's Minecraft moves into the host's world by itself; a joiner who travels alone leaves the group and hosts. Next: L4b-4 (Steve's hidden visitor character in Skyrim; plugin work, needs the owner to test), then the two-PC group travel test. **CSVO option BUILT (launcher 0.8.3, `Modlist.cs`):** Settings, SKYRIM: RP2 COPY or MODLIST; with a modlist Play starts Skyrim Together through MO2 (launcher plan, "CSVO option", step 3); owner's test 0e.

Where the rest stands:
- **Step 5, avatar rendering:** Steve in Skyrim and the Dragonborn in Minecraft both work on the shared method (DECIDED,
  master design 4.4 item 1b; spec `protocol/avatar-link.md`): look, movement, terrain, water, his Skyrim interface, combat
  and death. Open polish is under "Open tasks". All step 5 branches up to `dragonborn-combat` are merged into `main`.
- **Prototype 3 (Skyrim multiplayer layer):** Skyrim Together Reborn first (DECIDED, owner, November 23); research
  `docs/research/skyrim-multiplayer-layer.md`; STR 1.8.4 in the test copy (`third_party/skyrim-together.md`). Test 1 (one PC)
  PASSED with plugin 1.0.9. Death during a visit: option A with the kneel (DECIDED; master design 4.12 item 11). Test 3
  (two players) waits until the owner has a second player. Blocks and avatars through our coordinator (PROPOSED).
- **Characters (DECIDED, owner, November 19; master design 4.4 item 1e):** chosen in the launcher, fixed for the session;
  many Dragonborns and Steves, each a separate character. J and Y are test tools only.
- **Checking (owner, November 20):** build only the part that changed; run `scripts\check-all.ps1` only with a reason.
- Current versions: launcher and hub 0.8.3 (branch `launcher-l6`, from `launcher-l3`; 0.3.5 on main), Skyrim Together: our 1.8.4 build with `--connect`, Skyrim plugin 1.0.17, avatar link 29, Minecraft mod 0.3.8 (Minecraft 26.3; test
  client with Iris 1.11.7 and Sodium 0.9.2), importer (C#, .NET 10).

Done earlier (details in `docs/history/2026-11.md`): Phase 0, Phase 1 (tagged `prototype-1`), Phase 1b, steps 1 to 4a, and
step 5's passed parts (5b to 5e, 5d-0 to 5d-8, 6c interface, 6d combat). Test keys: `docs/test-keys.md`.

## Open tasks

Launcher:
- [ ] L6b, L6c, then group travel and L5 (plan). [Claude Code working on L6]
- [ ] Minecraft opens in a window: its own setting (`fullscreen:false` in `adapters\minecraft\run\options.txt`; F11 is
  true fullscreen). Minecraft has no borderless mode; our mod making it borderless and screen-sized is planned with the
  travel overlay (L5; master design 11.4 item 14, PROPOSED).

Prototype 3 leftovers (plugin 1.0.9):
- [ ] "BleedOutStop" is not taken by his behaviour graph (he stands up on respawn anyway).
- [ ] TEMPORARY key-press log in `DragonbornControls`; remove when no longer needed.
- [ ] One "left the space (a save was loaded?)" visit end before the death tests (owner asked; cause not found).

Step 5 (avatar rendering):
- [ ] **Under CSVO, Steve is not drawn:** another mod (likely Community Shaders) has already taken the call to
  Main::RenderWorld in the frame function, so AvatarRender finds 0 calls (plugin 1.0.17 log). Follow that mod's jump to
  hook after it, or hook elsewhere. The game itself starts since 1.0.17 (trampoline set up at start).
- [ ] Bones (5d-3 and 5d-6a follow-up; owner, November 20: skip fingers for now): the skeleton file has all 99 bones, but
  the running player 3D has 50 named nodes (no fingers, toes, forearm twists). Find what drops them (0.66 logs every
  object under the right hand), then send and map all of them; the nearest-bone stopgap (0.65) then goes.
- [ ] Steve's exporter gaps (5d-5c): a Fabric mesh on a held item; items whose place in the hand changes while the item
  looks the same; the first-person arm is still streamed as triangles.
- [ ] Water polish (later; owner, November 19): the swim piece flips between two heights at a shore; plugin 0.60 not yet
  tried in the deep cave; a dry cave beside water, below its surface, may count as water.
- [ ] Does Steve swim in Skyrim's placed rivers and streams? His water map comes from the cell's water height lookup
  (`StevePuppet.cpp`), which may not see placed water (UNVERIFIED).
- [ ] The Dragonborn in Minecraft, later (owner): the bow is still buggy in some way (TEMPORARY mouse and attack-state logs
  stay); stagger in Minecraft (asked the owner, no answer yet); typed text in menus; Skyrim's menu sounds wait in its
  stopped audio engine and all play when Skyrim comes to the front; TEMPORARY raw-data dump still written (5d-6a).
  6d-3 polish: (b) block, (c) armour, (f) bed (test 1). Spell crash (J with a spell readied): dropped unless it happens
  again; Crash Logger stays in the test copy (`third_party/crashlogger.md`).
- [ ] **Shaders (branch `minecraft-shaders`; `third_party/iris-sodium.md`):** he is smooth, shaded and has a shadow
  (passed). Next: make him lit realistically (check for a darkness bug, then his Skyrim normal and shine maps as labPBR;
  PROPOSED). Steve's first-person hand does not show in Skyrim with shaders (bug, noted).
- [ ] Later for his look: appearance descriptions and samplers for worn items (Skyrim armour first); shared surfaces and
  controls vocabularies (spec section 8).
- [ ] Later in 5d: the player's own face (OPEN), normal maps and Skyrim-like shading; the model tool as a compiled jar
  using the launcher's Java (today it needs the project's JDK).
- [ ] 5e-3. Steve's footsteps fix: owner test 3.
- [ ] 5e-5. The rest of Steve: hunger and eating, bows, shields, item use; then Skyrim lighting on Steve.
- [ ] 5e-2 details for later: measure the real knockback distance; Minecraft's knockback hop; no red flash during the
  hurt cooldown.
- [ ] 5e-4 detail (low priority): Steve sinks a little into rounded tops such as log piles.
- [ ] Bug (owner, November 16, for later): while Steve is shown in Skyrim, Esc does not open Minecraft's pause menu.
  Start in `SteveControls.cpp` (which keys Skyrim passes to Minecraft) and whether Skyrim's own menu takes Esc first.

Postponed by the owner:
- [~] 4b walk-in portals; 4c an item through the ledger (fold in: Minecraft's background return spot is kept only in
  memory). Effect player and demo video: after prototype 5. LAN check: later (single player first).

Waiting on the owner:
- [ ] Confirm master design 8.1 setup choices (PROPOSED).
- [ ] Decide whether donations for server costs are allowed (section 5, server phase 3).
- [ ] Read the owner's ideas note: recorded in master design 4.12 item 9 (bed) and O23. The file
  "Ideas written by human.txt" is the owner's and is left uncommitted.

## Tests waiting for the owner

Most important first. Tick a line when the owner has reported, then move it to the history file. Full background for each
is in the history file's session entries. Start a test with the **Ready Player-2** shortcut and Play (it runs the hub); the
other game starts from its card or its RP2 shortcut.

0d. [ ] **L4b-4 and group travel on two PCs (launcher 0.8.2, plugin 1.0.14; both PCs updated):** this PC hosts as a
   Dragonborn (PLAY AS, HOST); the second PC joins as Steve. Host: `portal skyrim minecraft` in the HUB box, then back
   with `portal minecraft skyrim`. Expected: the second PC follows each move by itself; on its first Skyrim visit, Skyrim
   makes "RP2 Visitor" (a new game in Riverwood, no opening), connects and appears next to the host, with Steve shown on
   that PC. Send both PCs' `hub.log` and say what each screen showed.
0e. [ ] **CSVO from the launcher (launcher 0.8.3; CSVO plan step 3):** close Skyrim and MO2. Ready Player-2 shortcut,
   SETTINGS, SKYRIM: MODLIST (pick `C:\Modlists\CSVO` if it asks; the line below must say READY). BACK, PLAY, PLAY AS
   Skyman, HOST. Expected: Skyrim Together's server window, then Skyrim with CSVO's look (through Mod Organizer 2, its
   window may show too), Skyman's save loads by itself, connected, READY in the launcher. Say what showed, and send
   `hub.log`. RP2 COPY switches back.
0c. [ ] **CSVO: MULTIPLAYER WORKED (owner, November 28) on both PCs through Skyrim Together. One crash after 21 min (Skyrim's actor loading, Ralof; cause unknown, the owner used Quick Start, not coc). Next: the launcher option for CSVO (built: test 0e); Steve under CSVO; check the visitor's coc start.** Earlier: installed (November 28, `C:ModlistsCSVO`, with its own 1.6.1170 "Game Root"); next: Defender exclusion, BethINI, one plain SKSE start from MO2; then the hand test with the prepared "Ready Player-2" mod. Was: install CSVO with Wabbajack on this PC (launcher plan, "CSVO option"; instructions in the
   conversation of November 28 and on https://inthebottle.github.io/CSVO/getting-started), start it once through its
   Mod Organizer 2, and tell Claude the install folder. Keep the Wabbajack downloads folder (for the second PC).
0. [ ] **Updater, first release (launcher 0.8.0):** done: `gh` signed in, repository public (owner, November 28),
   release v0.8.0 published (https://github.com/Llghts0ng/ReadyPlayer2/releases/tag/v0.8.0; SHA-256 matches). Left: the
   last USB install of `ReadyPlayer2-Setup-0.8.0.exe` on the second PC (or download it from that release page there);
   Play: the Minecraft line downloads Prism again, the sign-in is kept. From then on: Settings, CHECK FOR UPDATES. (L6c on the second PC: setup passed through 0.6.4 and multiplayer Skyrim worked, owner, November 28.)
0b. [ ] **Shaders switch (launcher 0.7.3):** close Minecraft. SETTINGS, scroll down, MINECRAFT SHADERS: ON. Start
   Minecraft from the launcher: shaders on (Complementary Reimagined; on another PC it downloads first). OFF: next start
   without shaders. (L4b-2 start on travel PASSED, owner, November 28: same world on the second trip; Skyrim multiplayer
   worked; shaders were missing in Prism's Minecraft, which led to this switch.)
1. [ ] **6d-3 polish (plugin 1.0.2 or later), later (owner):** a survival world, J. (b) Hold block (right click) facing a
   zombie: less damage; from behind: full. (c) Heavier armour: less damage. (f) Optional: sleep in a bed (E), die, respawn
   there. Known: fire and lava are plain damage; Minecraft's own hurt sound plays too; his Skyrim items do not drop yet.
2. [ ] **Shaders, full check.** Open a world: shaders on? (K toggles them, outside a visit.) J: the Dragonborn drawn and
   lit, Skyrim's HUD, I with the 3D item, P; J back. Then Steve: Y and `/bridge portal skyrim`: Minecraft's HUD over
   Skyrim, Steve drawn (his first-person hand is missing: known). Screenshots of the Dragonborn in daylight and at night.
3. [ ] **5e-3, Steve's footsteps.** Trip to Skyrim (`/bridge portal skyrim`), Y. Walk on grass, a road, snow, a wooden
   floor indoors, stone. Expected: matching Minecraft footsteps. Say what differs.
4. [ ] **Steve-block test, NPC reactions** (low priority). K places a block near an NPC: do they walk around it, or
   through it?
5. [ ] **Safe home with a follower and a horse** (low priority). H with a follower nearby, and while riding.
6. [ ] **Watch for:** "Steve puppet off/on" every 20 to 40 seconds (seen in the first 5e-2 test): Steve stutters or the
   controls briefly return to the Dragonborn.
