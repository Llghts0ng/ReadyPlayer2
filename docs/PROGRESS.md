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
  movement and combat (on a trip), HUD and inventory, sounds. The old path stays until the shared method looks identical.
- **Dragonborn in Minecraft (5d):** body sampled (5d-1) and drawn (5d-2) confirmed; pose from Skyrim (5d-3) works, fix for
  the stretching built (plugin 0.18), retest waiting. Steve sampled from the Minecraft install (5d-4) passed.
- **Steve on the shared method (5d-5a):** built, retest waiting (on a trip; N key fixed in 0.18).
- **Next to build:** the owner's tooling request (log collector, automatic checks, automated Minecraft screenshots), then
  5d-5b, Minecraft's live exporter (own skin, armour, held items, hurt flash). Then the Skyrim multiplayer layer
  (owner's order).
- Current versions: Skyrim plugin 0.18, avatar link 14, Minecraft mod 0.3.0 (Minecraft 26.3), importer (C#, .NET 10).

Done before step 5 (details in `docs/history/2026-11.md`): Phase 0 (setup), Phase 1 (Dragonborn's shout in Minecraft,
tagged `prototype-1`), Phase 1b (both games in background mode), steps 1 to 3 (Steve blocks, safe home, bridge), step
4a (trips and window swapping). Test keys and commands: `docs/test-keys.md`.

## Open tasks

Step 5 (avatar rendering):
- [ ] 5d-3. Dragonborn's pose from Skyrim: retest after the 0.18 fix (test 1). Skyrim's live skeleton (test copy) has 50
  nodes and no finger or toe bones at all, while the importer read the Steam install's (modded) 99-node skeleton: the
  importer must read the install the game runs (the test copy now; the player's install later).
- [ ] 5d-5. Steve on the shared method; triangle streaming stays until the new Steve looks identical.
  - [ ] 5d-5a. Body (Minecraft pose sender, Skyrim drawer, N key compares): retest on a trip (test 2).
  - [ ] 5d-5b. Minecraft's live exporter: the player's own skin, armour, held items, cape, hurt flash; then remove the
    old path.
- [ ] 5d-0. Minecraft blocks in Skyrim's physics (J key): owner test 3; decides how the Dragonborn moves in Minecraft.
- [ ] 5d-6. Appearance descriptions and samplers for worn items (Skyrim armour first); shared surfaces and controls
  vocabularies (spec section 8).
- [ ] Later in 5d: the player's own face (OPEN), normal maps and Skyrim-like shading; the model tool as a compiled jar
  using the launcher's Java (today it needs the project's JDK).
- [ ] 5e-3. Steve's footsteps fix: owner test 4.
- [ ] 5e-5. The rest of Steve: hunger and eating, bows, shields, item use; then Skyrim lighting on Steve.
- [ ] 5e-2 details for later: measure the real knockback distance; Minecraft's knockback hop; no red flash during the
  hurt cooldown.
- [ ] 5e-4 detail (low priority): Steve sinks a little into rounded tops such as log piles.

Postponed by the owner:
- [~] 4b walk-in portals; 4c an item through the ledger (fold in: Minecraft's background return spot is kept only in
  memory). Effect player and demo video: after prototype 5. LAN check: later (single player first).
- [~] GitHub: no push and no new repository until the owner says otherwise (local commits only).

Tooling (owner, November 16: "do all"):
- [x] Log collector (`scripts\collect-logs.ps1`), checked on the owner's logs.
- [ ] `scripts\check-all.ps1` and the Minecraft client game test (`src/gametest`, screenshots): written, NOT YET BUILT
  OR RUN (the owner was testing). First run: `scripts\check-all.ps1 -GameTest`, fix what fails, look at the 4 pictures.
- [ ] Then a Minecraft test-menu button and a Skyrim help key (owner asked, "if easy").

Waiting on the owner:
- [ ] Confirm master design 8.1 setup choices (PROPOSED).
- [ ] Decide whether donations for server costs are allowed (section 5, server phase 3).
- [ ] Read the owner's ideas note: recorded in master design 4.12 item 9 (bed) and O23. The file
  "Ideas written by human.txt" is the owner's and is left uncommitted.

## Tests waiting for the owner

Most important first. Tick a line when the owner has reported, then move it to the history file. Full background for each
is in the history file's session entries.

1. [ ] **5d-3 again, the Dragonborn copies Skyrim (fix for the stretching).** RP2 2 (Minecraft, open a world, F3+P,
   `/dragonborn`, F5 until you see his front), RP2 3 (Skyrim, outdoor save), U in Skyrim, Alt+Tab to Minecraft and
   watch. Expected: no stretching; hands and feet move with the arms and legs (fingers do not bend yet). Then
   `/dragonborn` again to switch him off. Say "done": Claude Code reads the logs (they now list the bones).
2. [ ] **5d-5a again, on a trip (N key fixed).** RP2 1 (hub), RP2 2 (Minecraft, open a world), RP2 3 (Skyrim, load a
   save). In Minecraft type `/bridge portal skyrim`: Skyrim comes to the front. Press Y, then F5 for third person. Walk,
   sprint (Ctrl) and jump, swim, hit something: it should feel like Minecraft. Press N: the new Steve, same moves. Press
   N again: the old Steve comes back. Expected: both look and move the same (new one: default skin, no held item, no red
   flash). Screenshots of each, then say "done".
3. [ ] **5d-0, Minecraft blocks in Skyrim's physics (J key; go/no-go for 5d).** Only Skyrim (RP2 3). Outdoors on
   flat-ish ground, Steve not shown, press J: walk through the lone control block, up the four steps (jump if walking
   fails), onto the platform, around the pillar, into the wall, down the hole; J again removes them. Say what works. Do
   not save with the blocks in place.
4. [ ] **5e-3, Steve's footsteps.** RP2 1, 2 and 3, trip to Skyrim (`/bridge portal skyrim`), Y. Walk on grass, a road,
   snow, a wooden floor indoors, stone. Expected: matching Minecraft footsteps. Say what differs.
5. [ ] **Steve-block test, NPC reactions** (low priority). K places a block near an NPC: do they walk around it, or
   through it?
6. [ ] **Safe home with a follower and a horse** (low priority). H with a follower nearby, and while riding.
7. [ ] **Watch for:** "Steve puppet off/on" every 20 to 40 seconds (seen in the first 5e-2 test): Steve stutters or the
   controls briefly return to the Dragonborn.
