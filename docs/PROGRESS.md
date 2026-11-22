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
- Current versions: Skyrim plugin 0.96 (branch `dragonborn-combat`, from `minecraft-shaders`, from `inventory-3d-item`, from
  `main`), avatar link 26, Minecraft mod 0.3.0 (Minecraft 26.3; test client with Iris 1.11.7 and Sodium 0.9.2), importer (C#, .NET 10).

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
- [x] 5d-7 PASSED (owner, November 18 and 19; plan `docs/research/minecraft-terrain-in-skyrim.md`): Minecraft's terrain as
  collision boxes in Skyrim, kept up as he walks, re-centring, jump, step assist, doorways, Skyrim moves Minecraft's player and
  its window drives him. Full record: history file, November 18 and 19. Owner's rule (November 19): your own Dragonborn must
  stay exactly in sync in multiplayer; other visitors may lag a little.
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
    6c-3 PASSED (owner, November 20: "looks great"; branch `inventory-3d-item`, plugin 0.84): the item menus' 3D item is
    taken from its own geometry pass onto the screen (inside Inventory3DManager::Render) into a picture of its own and laid
    on with Skyrim's coverage; TAA jitter off while it is drawn. Accepted for now (owner): edge pixels shimmer a little.
    6c-3b PASSED (owner, November 20: "looks great first pass"; plugin 0.85): spells and shouts in the magic menu. Interface
    plan done. NEXT (owner, November 20): combat before perfecting lighting; plan DECIDED ("go ahead"); 6d-1 built:
    `docs/research/dragonborn-combat-in-minecraft.md` (branch `dragonborn-combat`).
    (combat recommended). Open: typed text in menus; Skyrim's menu sounds
    wait in its stopped audio engine and all play when Skyrim comes to the front (to settle when its sounds play in
    Minecraft).
  - Spell crash (pressing J with a spell readied): dropped by the owner (November 20) unless it happens again; Crash Logger
    stays installed in the test copy (`third_party/crashlogger.md`).
- [ ] **Shaders in Minecraft (owner, November 20: try now; branch `minecraft-shaders`):** Iris 1.11.7 + Sodium 0.9.2 in the
  test client only, with Complementary Reimagined r5.10 (`third_party/iris-sodium.md`). Startup check passed (pack loads,
  no mixin conflicts). Owner (November 20): shaders work and light him, but he looked blocky: fixed by drawing triangles
  (`DragonbornRenderTypes`, registered with Iris as mob drawing): smooth, but skin glowed: skin has no usable normals in
  Skyrim's data (gltf-check: about 0.0 agreement), 0.86 makes smooth ones (passed); his shadow: shadow pass registered (passed: "looks good"). HUD and menus work with shaders. Then make him lit
  realistically (check for a darkness bug, then his Skyrim normal and shine maps as labPBR for the pack; PROPOSED).
  - Later for his look (after 5d-6b, passed): appearance descriptions and samplers for worn items (Skyrim armour first);
    shared surfaces and controls vocabularies (spec section 8).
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

1. [ ] **6d-1 retest, stand-ins never deleted (plugin 0.96; only Skyrim rebuilt).** Round 2 (owner, November 22): disabling is
   safe, deleting crashed. 0.96 keeps and reuses stand-ins; Shift+J and Shift+N now work from Minecraft's window. J; walk
   among mobs for a few minutes, letting them come and go out of range; Shift+J to see the stand-ins. Round 1 (0.94, Skyrim's world): A, B, C all survived their stagger;
   Shift+N (disable and delete all three) crashed. Now Shift+N disables ONE person per press (C, then B, then A). In Skyrim's
   world: N, N, N (wait 3 s each), then Shift+N three times, a few seconds apart; say which press crashed. Then the same on
   Minecraft's terrain (J). Round 1 steps were: N, wait
   3 s; N (person B; press E on it); N, wait 3 s. Then J into Minecraft and do the same. Say after which press it crashed.
   Shift+N clears. Before: 6d-1 mostly passed (owner, November 22, plugin 0.92: "It worked pretty good"; the rabbit named, its health bar
   showed, hits landed; main thread confirmed, 0 thread changes).** E on a stand-in crashed (it turned to talk: the same
   movement-code crash); 0.93 blocks activating stand-ins. OPEN before 6d-2: stand-ins crash whenever they try to move
   (hit reactions will). Earlier: 0.91's SKSE task queue also ran on
   worker threads (crashed); 0.92 hooks Skyrim's main-loop update (36544 + 0x160). J; walk and jump on the terrain,
   swim, break and place a block (all moved to the main thread); then mobs close by, look at one (crosshair name), Shift+J
   (stand-ins follow them). Earlier: crash research (owner, November 22): cause found, our visit code ran on Skyrim's
   worker threads (log: six threads); fix PROPOSED in the combat plan, waiting for the owner. 0.90 crashed too. 0.90 does not move a new
   stand-in until its 3D and physics body exist (every version moved it the frame it was made). Earlier: 0.88 still crashed (same place, AI off), so the AI
   package was not the cause. 0.89 places them the Papyrus way (PlaceObjectAtMe) and blocks their movement. Earlier: 0.87 crashed twice as the first stand-in
   appeared (it ran a default AI package and path-found in the space cell, no navmesh; Crash Logger); 0.88 switches its AI
   off at once. Same test: J, click
   Minecraft's window, stand close to a mob (a cow, a zombie at night or from a spawn egg) and look at it: Skyrim's crosshair
   should name it ("Talk Cow" or similar; the word before it may be odd). Shift+J: invisible people appear where the mobs
   are, sized like them, following them. I read the log ("Minecraft mobs").
2. [ ] **Shaders, Steve with shaders on.** Y, then `/bridge portal skyrim`: Minecraft's HUD over Skyrim, Steve drawn in Skyrim.
   Owner (November 20): Steve's first-person hand does not show in Skyrim (bug, noted; maybe the shaders).
   Done (owner, November 20): Dragonborn smooth, skin shaded, shadow right ("looks good"). Earlier: 0.86 skin PASSED; his
   shadow was long stretched lines following him (shadow pass not registered); now registered as SHADOW_ENTITIES. Expected:
   a body-shaped shadow. Earlier: triangles made him smooth but his skin glowed (Skyrim
   keeps no normals for skin); 0.86 makes skin normals from its shape. Expected: face, arms and legs shaded like the armour.
   Earlier: shaders work,
   he is lit, but blocky (Iris flattens quads); now drawn as triangles. J, look at his face and arms in daylight. Then the
   rest of the check: RP2 1, 2,
   3; open a world: shaders on? (K toggles them, outside a visit.) Then J: the Dragonborn drawn and lit, Skyrim's HUD, I
   with the 3D item, P; J back. Then Steve: Y and `/bridge portal skyrim`: Minecraft's HUD over Skyrim. Say what breaks;
   screenshots of the Dragonborn in daylight and at night help.
3. [ ] **5e-3, Steve's footsteps.** RP2 1, 2 and 3, trip to Skyrim (`/bridge portal skyrim`), Y. Walk on grass, a road,
   snow, a wooden floor indoors, stone. Expected: matching Minecraft footsteps. Say what differs.
4. [ ] **Steve-block test, NPC reactions** (low priority). K places a block near an NPC: do they walk around it, or
   through it?
5. [ ] **Safe home with a follower and a horse** (low priority). H with a follower nearby, and while riding.
6. [ ] **Watch for:** "Steve puppet off/on" every 20 to 40 seconds (seen in the first 5e-2 test): Steve stutters or the
   controls briefly return to the Dragonborn.
