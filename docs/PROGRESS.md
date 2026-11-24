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
  (bridge message `traveller`; launcher 0.3.5, mod 0.3.3; PASSED, owner, November 24). **L2 is finished.** **Merged into `main` (owner, November 24). Next: L3 (Find World: host and join).**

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
- Current versions: launcher and hub 0.3.5, Skyrim plugin 1.0.11 (1.0.13 on branch `dragonborn-smooth-visit`), avatar link 29, Minecraft mod 0.3.3 (0.3.4 on branch `dragonborn-smooth-visit`) (Minecraft 26.3; test
  client with Iris 1.11.7 and Sodium 0.9.2), importer (C#, .NET 10).

Done earlier (details in `docs/history/2026-11.md`): Phase 0, Phase 1 (tagged `prototype-1`), Phase 1b, steps 1 to 4a, and
step 5's passed parts (5b to 5e, 5d-0 to 5d-8, 6c interface, 6d combat). Test keys: `docs/test-keys.md`.

## Open tasks

Launcher:
- [ ] L3 to L6 (plan).
- [ ] Minecraft opens in a window: its own setting (`fullscreen:false` in `adapters\minecraft\run\options.txt`; F11 is
  true fullscreen). Minecraft has no borderless mode; our mod making it borderless and screen-sized is planned with the
  travel overlay (L5; master design 11.4 item 14, PROPOSED).

Prototype 3 leftovers (plugin 1.0.9):
- [ ] "BleedOutStop" is not taken by his behaviour graph (he stands up on respawn anyway).
- [ ] TEMPORARY key-press log in `DragonbornControls`; remove when no longer needed.
- [ ] One "left the space (a save was loaded?)" visit end before the death tests (owner asked; cause not found).

Step 5 (avatar rendering):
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
- [ ] **The Dragonborn looks low frame rate in Minecraft (owner, November 24; Claude Code working on this, branch `dragonborn-smooth-visit`).** Plugin 1.0.12 (Windows' background throttling off during a visit): still choppy; its log: behind Minecraft ~21 fps with 30 ms of each 47 ms frame in Present (even in front only ~35 fps). Plugin 1.0.13 (vsync off during a visit while Skyrim is behind): PASSED, owner: "that pretty much fixed it"; ~57 fps behind, 0.1 ms in Present. Left: choppy only when falling fast after a jump (Skyrim's ~57 positions a second shown in Minecraft's ~120 frames). Mod 0.3.4: Minecraft blends his place and the camera place between Skyrim's last two frames (`VisitSmoothing`); waiting for the owner's test. Minecraft log: drawn at about 120 fps, but
  only about 21 new poses a second from Skyrim; Skyrim's log: 211 poses in 10 s, so Skyrim itself runs about 21 fps behind
  Minecraft's window (its own 10 fps cap is already lifted while Minecraft wants his pose). Proposed: (1) find what slows
  Skyrim behind a window (Windows 11 power throttling of background processes is the first suspect, UNVERIFIED) and opt
  out during a visit; (2) Minecraft blends between Skyrim's last two poses and places, so he stays smooth at any Skyrim rate.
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

0. [ ] **Fast falls as the Dragonborn in Minecraft (mod 0.3.4, plugin 1.0.13, branch `dragonborn-smooth-visit`).** Same
   trip as before; jump off something high and fall. Smooth now? Turning with the mouse must not feel delayed.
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
