# Progress

The live state of the project: read in full at the start of every session. Keep it under about 150 lines. When a step
is finished, update "Now", "Open tasks" and "Tests waiting", and add a 3 to 5 line entry at the top of "Sessions" in
`docs/history/<year>-<month>.md` (what was done, what is broken, what is next). Finished items leave this file: they live
in the history file and in `git log`. Decisions go in `MASTER_DESIGN.md`. How to build and check: `docs/dev-notes.md`.

## Now

**Step 5, avatar rendering** (master design section 12 and 4.4).
- **Method for every character (DECIDED, owner, November 16, 2026; master design 4.4 item 1b):** appearance file (glTF)
  plus appearance description (game IDs) plus pose stream; your own avatar exported live by your home game, others built
  by each viewer's sampler; one drawer per visited game. Spec: `protocol/avatar-link.md`. Build for many games from the
  start; 3D games only for now.
- **Steve in Skyrim (5b, 5c, 5e):** confirmed by the owner on the old method (triangle streaming from SkyCraft): look,
  movement and combat (on a trip), HUD and inventory, sounds. The old path is removed in 5d-5c (below).
- **Dragonborn in Minecraft (5d):** body sampled (5d-1), drawn (5d-2) and posed by Skyrim (5d-3) all confirmed by the owner
  (fingers follow the hands; they do not bend yet). Steve sampled from the Minecraft install (5d-4) passed.
- **Steve on the shared method (5d-5a):** confirmed on a trip (owner: "all looked good"; N back to the old Steve: "worked,
  I think").
- **Checking (owner, November 20: no longer after every change):** build only the part that changed; run
  `scripts\check-all.ps1` (`-GameTest` for the Minecraft screenshots) only when there is a reason (dev-notes, "Ways to check").
- **5d-5b passed (owner, November 16: "I think everything else is working good"):** Minecraft's live exporter writes
  Steve's appearance file from what Minecraft draws (own skin, armour with trims and dye, held items, shield, cape; hurt
  flash as a pose flag).
- **5d-5c passed (owner, November 18: Steve in Skyrim "worked"):** the old Steve (streamed body triangles) and the N key
  are removed. Branch `dragonborn-ground-check` (5d-5c plus 5d-0) is tested and ready for the owner to merge.
- **Dragonborn on Minecraft blocks (5d-0) passed with real collision objects** (owner, November 18: "It worked this
  time"; option A DECIDED). **Now:** 5d-7a to 5d-7c passed, with smooth walking and jumping from Minecraft's window and
  long walks (re-centring). **Water (5d-8) done for now (owner, November 19: "pretty good for now"):** one big invisible swim piece
  (512 x 512 blocks, 384 deep) in the middle of the space, which re-centres him within 150 blocks, so he never crosses
  a join (every join cost Skyrim a frame of water; record: `docs/research/minecraft-water-swim-gaps-summary.md`).
  Branch `minecraft-terrain` (5d-7, 5d-8) is ready for the owner to merge; `dragonborn-real-character` (5d-6a, built on it) too. **Next (DECIDED, owner, November 19):**
  finish the Dragonborn in Minecraft first: (1) his real character (race, face, armour, weapons; 5d-6), research first;
  (2) combat; (3) Skyrim's interface over Minecraft (sub-order PROPOSED). Then the Skyrim multiplayer layer (prototype 3). The visiting
  Dragonborn takes Skyrim's fall damage for now (DECIDED, owner, November 19). O24 stays open (owner).
- **Characters (DECIDED, owner, November 19; master design 4.4 item 1e):** chosen in the launcher, fixed for the session
  (no switching mid-game); many Dragonborns and Steves, each a separate character. J and Y are test tools only.
- Current versions: Skyrim plugin 0.74 (branch `dragonborn-real-character`, from `minecraft-terrain`), avatar link 25, Minecraft mod 0.3.0 (Minecraft 26.3), importer (C#, .NET 10).

Done before step 5 (details in `docs/history/2026-11.md`): Phase 0 (setup), Phase 1 (Dragonborn's shout in Minecraft,
tagged `prototype-1`), Phase 1b (both games in background mode), steps 1 to 3 (Steve blocks, safe home, bridge), step
4a (trips and window swapping). Test keys and commands: `docs/test-keys.md`.

## Open tasks

Step 5 (avatar rendering):
- [ ] 5d-3 follow-up, now also 5d-6a (owner, November 20: "why cant we use the correct amount of bones and map them
  exactly?"): the test copy's skeleton FILE has all 99 bones (importer, November 20; vanilla, not modded), but the running
  player 3D has 50 named nodes (no fingers, toes, forearm twists), so meshes get null bones. Find what drops them (0.66
  logs every object under the right hand), then send and map all of them; the nearest-bone stopgap (0.65) then goes.
- [ ] 5d-5. Steve on the shared method.
  - [x] 5d-5a. Body (Minecraft pose sender, Skyrim drawer): owner confirmed on a trip, November 16.
  - [x] 5d-5b. Minecraft's live exporter: owner's test passed, November 16.
  - [x] 5d-5c. Old path removed: owner's test passed, November 18. Still not covered by the exporter (nothing falls back):
    a Fabric mesh on a held item (vanilla items do not use one), and items whose place in the hand changes while the item
    looks the same (the file keeps the place from the export). The first-person arm is still streamed as triangles.
- [ ] **5d-7: Minecraft's real terrain as collision objects in Skyrim** (option A, owner November 18). Plan confirmed
  by the owner (November 18): `docs/research/minecraft-terrain-in-skyrim.md` (branch `minecraft-terrain`).
  Nearby chunk sections (owner's idea), each block's own collision boxes, merged in Minecraft into large boxes, placed in
  Skyrim from a generated set of box sizes, in a new empty cell. Sub-steps: 5d-7a terrain arrives (J; plugin 0.25, link
  17, importer `--only blocks`); then
  5d-7b Skyrim moves Minecraft's player, 5d-7c new sections as he walks and changed blocks resent.
  **5d-7a test passed with notes (owner, November 18):** the ground matches; no water yet (must be Skyrim water so he
  swims the Skyrim way); he cannot walk up slabs or stairs as Steve does; jumping up a block is very hard; the stones
  may be invisible in the end (kept for tests). DECIDED (owner, November 18; order: jump and hidden boxes, then slabs
  and stairs, water after 5d-7b): his jump raised to Minecraft's 1.25 blocks while in Minecraft; boxes hidden but solid
  (Shift+J shows them); Skyrim water objects over Minecraft's water. **Plugin 0.26 passed (owner, November 18: "it all
  worked")**: jump peaks 1.22 blocks; step assist (lifts him onto ledges up to 0.6 blocks; PROPOSED instead of ramps,
  since Skyrim has no step-up setting) passed with a 70 ms lift in 0.27 (owner: "everything is good now"; smoother stairs
  are a later improvement). Jumping against a block no longer snags (0.28, owner: "a good fix"). Doorways fixed (0.30,
  owner: "fixed"): his convex hull was 0.61 x 1.93 blocks, now fitted to Minecraft's 0.6 x 1.8 player box while in
  Minecraft (body drawn unchanged). **5d-7b passed (owner, November 18: "everything went good"; plugin 0.31, link 18):** Skyrim writes where its movement has put him every
  frame; Minecraft's player follows instead of moving itself (`DragonbornVisit.java`, `PlayerTravelMixin`). Controlled
  from Skyrim's window for now. **5d-7b2 passed (owner, November 19: "it lagged a bit if i moved very fast, other than
  that its a pass"; plugin 0.32, link 19):** with Minecraft's window in front, Skyrim's own movement keys and the mouse go
  to Skyrim (`DragonbornControls.cpp` and `.java`); Minecraft's camera follows Skyrim's. Other keys and the mouse buttons
  stay Minecraft's for now (PROPOSED). Later improvement: the look lags on fast mouse moves (each turn goes to Skyrim and
  back before Minecraft shows it). **5d-7c passed (owner, November 19: no longer stuck, breaking and building worked; plugin 0.36, link 20; 0.33 to 0.35 failures in dev-notes 27 and 28):** while he is
  there, Minecraft sends sections that come into range (5 high now: 2 below his feet to 2 above), resends a section when
  a block in it changes (`TerrainChangeMixin`), and drops sections 2 away; Skyrim swaps only the boxes that differ, keeps
  old ones until the new ones are solid, and holds him at his last safe spot if he reaches a section not yet there.
  Jumps smooth since 0.38 (owner, November 19: "the fix worked"; Minecraft's server no longer corrects him, per player
  since 0.39 for multiplayer). **Re-centring passed (owner, November 19: walked far, left and came back with J "no
  problem"; plugin 0.39):** at 150 blocks from the space's centre a shifted copy of every box is built, and he moves onto
  it in one frame once solid. Boxes Skyrim refuses are tried again; ground counts as ready only when every box exists.
  Owner's rule (November 19): your own Dragonborn must stay exactly in sync in multiplayer; other visitors may lag a little.
- [ ] Water polish (later; owner, November 19): the swim piece flips between two heights at a shore; plugin 0.60 (deep
  piece, height changes only near the surface) is not yet tried in the deep cave; a dry cave beside water, below its
  surface, may count as water.
- [ ] Later polishing (owner, November 19): does Steve swim in Skyrim's placed rivers and streams? His water map comes
  from the cell's water height lookup (`StevePuppet.cpp`), which may not see placed water (UNVERIFIED).
- [ ] 5d-6. The Dragonborn's real character in Minecraft (branch `dragonborn-real-character`).
  - [x] 5d-6a PASSED (owner, November 20: "much better", arm fixed, jitter "that fixed it"; plugin 0.68, link 22): Skyrim's
    live exporter writes his real look (body, face, hair, armour, weapons) when it changes; Minecraft follows outfit changes.
    Known gaps: skin grey (no tint yet, 5d-6b); fingers do not bend and missing bones follow the nearest bone (the live
    skeleton has 50 of the file's 99 bones, open task above); TEMPORARY raw-data dump still written (remove when done).
  - Owner, November 20 (DECIDED): skip the finger bones for now; keep the TEMPORARY diagnostics until sure they are not
    needed; next, in order: (1) skin tint (5d-6b), (2) camera parity, then (3) the Dragonborn's Skyrim interface over
    Minecraft. (1) and (2) passed November 20. (3) researched: plan
    `docs/research/skyrim-interface-in-minecraft.md` (an overlay: Skyrim draws its menus into a see-through picture,
    Minecraft lays it over its frame; steps 6c-1 HUD, 6c-2 menus and keys, 6c-3 3D parts). Plan DECIDED (owner, November 20;
    his menus never pause the world). 6c-1 PASSED (owner, November 20: "the hud is all working"; transparency check clean,
    HUD, Loading, Fader and spinner menus caught). 6c-2 PASSED (owner, November 20: "All passed"; plugin 0.74): every key,
    the mouse buttons and wheel go to Skyrim, labelled from the first context down its stack that maps them; all of them
    while a Skyrim menu is open; T and / stay Minecraft's otherwise; skills and map menus sent as Skyrim's whole frame.
    6c-3 in progress (owner chose it, November 20; branch `inventory-3d-item`; 0.75 failed, 0.76 backdrop, 0.77 sky over the menus, 0.78 no item, 0.79 to 0.81 diagnostics, 0.82 close, 0.83 looks great but jitters, 0.84 untested, test 1 below): the item menus'
    3D item (Inventory3DManager::Render, Address Library 50882 / 51755) drawn into the picture like the menus. Open: typed text in menus; Skyrim's menu sounds
    wait in its stopped audio engine and all play when Skyrim comes to the front (to settle when its sounds play in
    Minecraft). The spell crash waits for combat (owner, November 20).
  - [ ] BUG (owner, November 20): Skyrim crashed pressing J with a spell in his hands (fire spell art adds 17 effect
    nodes to the pose walk: MagicRight, emitters). Log stops at the move into the space cell, before the interface turns
    on. Crash Logger installed in the test copy (owner allowed, November 20; `third_party/crashlogger.md`). Owner: look into it
    with combat, after the menus.
  - [x] 5d-6b PASSED (owner, November 20): skin, face and hair coloured as Skyrim colours them, baked into the file (skin
    tint and face formulas from Skyrim's shader as reproduced by Community Shaders, `GlbWriter.h`; the face's tint picture
    copied from the graphics card with DirectXTex). Normal maps later. Then appearance descriptions and samplers for worn items
    (Skyrim armour first); shared surfaces and controls vocabularies (spec section 8).
- [ ] Later in 5d: the player's own face (OPEN), normal maps and Skyrim-like shading; the model tool as a compiled jar
  using the launcher's Java (today it needs the project's JDK).
- [ ] 5e-3. Steve's footsteps fix: owner test 1.
- [ ] 5e-5. The rest of Steve: hunger and eating, bows, shields, item use; then Skyrim lighting on Steve.
- [ ] 5e-2 details for later: measure the real knockback distance; Minecraft's knockback hop; no red flash during the
  hurt cooldown.
- [ ] 5e-4 detail (low priority): Steve sinks a little into rounded tops such as log piles.
- [ ] Bug (owner, November 16, for later): while Steve is shown in Skyrim, Esc does not open Minecraft's pause menu.
  Start in `SteveControls.cpp` (which keys Skyrim passes to Minecraft) and whether Skyrim's own menu takes Esc first.

Postponed by the owner:
- [~] 4b walk-in portals; 4c an item through the ledger (fold in: Minecraft's background return spot is kept only in
  memory). Effect player and demo video: after prototype 5. LAN check: later (single player first).
- [x] GitHub: owner allowed publishing, November 18, 2026 (account Llghts0ng); a friend joins to help with the code
  (CLAUDE.md, "Contributors"; setup in `docs/setup.md`).

Tooling: log collector and automatic checks done (`docs/dev-notes.md`); test menus dropped by the owner (keys only).

Waiting on the owner:
- [ ] Confirm master design 8.1 setup choices (PROPOSED).
- [ ] Decide whether donations for server costs are allowed (section 5, server phase 3).
- [ ] Read the owner's ideas note: recorded in master design 4.12 item 9 (bed) and O23. The file
  "Ideas written by human.txt" is the owner's and is left uncommitted.

## Tests waiting for the owner

Most important first. Tick a line when the owner has reported, then move it to the history file. Full background for each
is in the history file's session entries.

1. [ ] **6c-3 still item (plugin 0.84).** 0.83: "looks great", but items jitter a little (Skyrim: still). 0.84 turns off the
   sub-pixel camera shift (TAA jitter) while the item is drawn. Same test: I, turn an item, watch it stand still.
   0.82 PASSED in the main (owner: "pretty close": item alone, no sky); dark fringes and
   streaks remained. 0.83 uses Skyrim's own coverage at the edges. Same test: I, look at a few items. Expected:
   the item alone over Minecraft (no sky, no Skyrim world). 0.81 found the item drawn straight onto the screen. 0.81 was
   triggered by a loaded item model (0.79 and 0.80 logged before an item was chosen). 0.80:
   it checks all 128 input slots and every draw kind. 0.79: the first 8 slots held no item. 0.79 saved the images
   the item paste reads (item-input-N.png). 0.78: no sky, but no item (the item is not drawn in Render: one full-screen paste).
   0.77: boots right, but Skyrim's sky covered the menus above its
   horizon (a full-screen sky fill in the item's own pass) and purple patches; 0.78 sends draws of 6 corners or fewer in that
   pass to Skyrim's own target. 0.76: the item appeared, but with Skyrim's world backdrop and
   green patches (one-target passes taken too); 0.77 takes only the two-target pass. 0.75 put Skyrim's whole world view over the
   menus (the item's drawing ends with a full-screen copy of its 3D scene); 0.76 catches only the scene, in a picture of its own. RP2 1, 2 and 3, J in Skyrim, click
   Minecraft's window, I, pick a few items (a sword, armour, a potion), and turn one with the mouse. Expected: the turning item
   in the middle as in Skyrim. Say if it is missing, a dark box, or see-through; I read the logs and the check picture.
2. [ ] **5e-3, Steve's footsteps.** RP2 1, 2 and 3, trip to Skyrim (`/bridge portal skyrim`), Y. Walk on grass, a road,
   snow, a wooden floor indoors, stone. Expected: matching Minecraft footsteps. Say what differs.
3. [ ] **Steve-block test, NPC reactions** (low priority). K places a block near an NPC: do they walk around it, or
   through it?
4. [ ] **Safe home with a follower and a horse** (low priority). H with a follower nearby, and while riding.
5. [ ] **Watch for:** "Steve puppet off/on" every 20 to 40 seconds (seen in the first 5e-2 test): Steve stutters or the
   controls briefly return to the Dragonborn.
