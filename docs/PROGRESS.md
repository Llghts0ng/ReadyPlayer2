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
- **Checking:** run `scripts\check-all.ps1 -GameTest` after every change (10 checks incl. 6 Minecraft screenshots; all pass).
- **5d-5b passed (owner, November 16: "I think everything else is working good"):** Minecraft's live exporter writes
  Steve's appearance file from what Minecraft draws (own skin, armour with trims and dye, held items, shield, cape; hurt
  flash as a pose flag).
- **5d-5c built, waiting for the owner's test (branch `remove-triangle-path`, November 18):** the old Steve (streamed body
  triangles) and the N key are removed; Steve's body comes only from his appearance file. **Next to build after the
  test:** the Dragonborn really working in Minecraft (owner, November 16), then the Skyrim multiplayer layer.
- Current versions: Skyrim plugin 0.23 (branch `dragonborn-ground-check`), avatar link 16, Minecraft mod 0.3.0 (Minecraft 26.3), importer (C#, .NET 10).

Done before step 5 (details in `docs/history/2026-11.md`): Phase 0 (setup), Phase 1 (Dragonborn's shout in Minecraft,
tagged `prototype-1`), Phase 1b (both games in background mode), steps 1 to 3 (Steve blocks, safe home, bridge), step
4a (trips and window swapping). Test keys and commands: `docs/test-keys.md`.

## Open tasks

Step 5 (avatar rendering):
- [ ] 5d-3 follow-up: Skyrim's live skeleton (test copy) has 50 nodes and no finger or toe bones at all, while the
  importer read the Steam install's (modded) 99-node skeleton: the importer must read the install the game runs (the test
  copy now; the player's install later). Fingers then match what Skyrim really animates.
- [ ] 5d-5. Steve on the shared method.
  - [x] 5d-5a. Body (Minecraft pose sender, Skyrim drawer): owner confirmed on a trip, November 16.
  - [x] 5d-5b. Minecraft's live exporter: owner's test passed, November 16.
  - [~] 5d-5c. Old path removed (built; owner's test 1 below). Still not covered by the exporter (now nothing falls back):
    a Fabric mesh on a held item (vanilla items do not use one), and items whose place in the hand changes while the item
    looks the same (the file keeps the place from the export). The first-person arm is still streamed as triangles.
- [~] 5d-0. Minecraft blocks in Skyrim's physics (J key). The invisible-planes method held him up but Skyrim always
  said "in the air" (two fixes failed, November 18). **Owner decided option A (November 18): real collision objects.**
  Trial built (plugin 0.23, branch `dragonborn-ground-check`): J places real stone blocks with their own collision, one
  object per block, planes off (`kRealObjects` in `McBlockCollision.cpp`). Owner's test 2 below. If it holds: plan how
  Minecraft's real terrain becomes objects near the player (merged boxes written like the importer's block mesh).
- [ ] 5d-6. Appearance descriptions and samplers for worn items (Skyrim armour first); shared surfaces and controls
  vocabularies (spec section 8).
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

1. [ ] **5d-5c, old Steve removed** (branch `remove-triangle-path`). RP2 1, 2 and 3 (RP2 3 installs plugin 0.20), trip to
   Skyrim (`/bridge portal skyrim`), Y. Expected: Steve looks as in your last test (skin, armour, held item, shield),
   walks, fights and turns as before; F5 to first person shows his arm and held item; N does nothing. Say what differs.
2. [ ] **Real blocks trial (option A), jumping on Minecraft blocks** (branch `dragonborn-ground-check`, includes test 1's
   change; plugin 0.23). RP2 3 only (as the Dragonborn, Y not pressed). Press J, jump up the four steps one by one, jump
   on the platform, walk off its edge, drop into the hole, then J to remove. Expected: he can jump again from every
   block, lands normally (no endless falling animation), and the game does not stutter when J places the blocks.
3. [ ] **5e-3, Steve's footsteps.** RP2 1, 2 and 3, trip to Skyrim (`/bridge portal skyrim`), Y. Walk on grass, a road,
   snow, a wooden floor indoors, stone. Expected: matching Minecraft footsteps. Say what differs.
4. [ ] **Steve-block test, NPC reactions** (low priority). K places a block near an NPC: do they walk around it, or
   through it?
5. [ ] **Safe home with a follower and a horse** (low priority). H with a follower nearby, and while riding.
6. [ ] **Watch for:** "Steve puppet off/on" every 20 to 40 seconds (seen in the first 5e-2 test): Steve stutters or the
   controls briefly return to the Dragonborn.
