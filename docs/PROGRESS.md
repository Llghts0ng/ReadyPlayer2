# Progress log

Read this at the start of every session. At the end of every session, add a new entry at the top
of "Sessions" and update "Current phase and next step" and "Tasks". Decisions go in
`MASTER_DESIGN.md`, not here.

## Current phase and next step

**Phase 1b: home-game feasibility (prototype 5's core tests, moved up).** Plan: master design section 12.
Phase 1 (prototype 1) is finished and tagged `prototype-1`.

**Phase 1b is finished** (both directions work; master design section 12).

**Steve-block feasibility test: passed** (step 1; NPC reactions not yet tested). Test keys in the
Skyrim test copy: K places a stone block against the face in view, L removes the block in view.

**Safe home: core passed** (step 2). Test key H sends the character to the holding cell and back to
the exact spot, also after saving and loading. No time freeze (owner: the game is online).

**Bridge: passed** (step 3; owner tested November 14, 2026; `protocol/bridge.md`). Start everything with
the numbered Desktop shortcuts (RP2 1 - Hub, RP2 2 - Minecraft test, RP2 3 - Skyrim test). Minecraft test
commands: `/bridge`, `/bridge say <text>`, `/bridge travel away|back`. Left from step 2: followers and
horses untested; the character's own timers while away (PROPOSED).

**Step 4, the portal loop:** 4a (trips and window swapping) passed. 4b (walk-in portals) and 4c (an item
through the ledger) are postponed by the owner ("the concept is working"). Test triggers for trips: O in Skyrim
(trip to Minecraft), `/bridge portal skyrim` in Minecraft, `portal <from> <to>` in the hub window.
The RP2 3 - Skyrim test shortcut installs the newest built plugin before starting Skyrim.

**Now: step 5, avatar rendering** (master design section 12 and 4.4).
- **Method for every character (DECIDED, owner, November 16, 2026; master design 4.4 item 1b):** appearance file (glTF)
  plus appearance description (game IDs) plus pose stream; your own avatar exported live by your home game, others built
  by each viewer's sampler; one drawer per visited game. Spec: `protocol/avatar-link.md`. Build for many games from the
  start; 3D games only for now.
- **Steve in Skyrim (5b, 5c, 5e):** confirmed by the owner, still on the old method (triangle streaming from SkyCraft):
  look, movement, HUD and inventory, combat, sounds (footsteps fix untested). Moves to the shared method in 5d-5; the
  old path stays until the new one looks identical. Rest of 5e-5 (hunger, bows, shields, item use, lighting) waits.
- **Dragonborn in Minecraft (5d):** 5d-1 body sampled (done), 5d-2 drawn (owner confirmed), 5d-3 pose from Skyrim (built,
  untested), 5d-4 Steve sampled from the Minecraft install (risk test passed). 5d-0 (Minecraft blocks in Skyrim's physics,
  J key) built, untested: decides how he will move in Minecraft.
- **Steve on the shared method (5d-5):** 5d-5a built (body, N key compares old and new), untested. **Next to build: 5d-5b**,
  Minecraft's live exporter (own skin, armour, held items, hurt flash). Then the Skyrim multiplayer layer (owner's order).
- **Before building, read `docs/dev-notes.md`** (how to build and check each part, and the pitfalls already found).
- Owner's tests waiting: "Tests waiting for the owner" below.

Every step follows the same loop: Claude builds one piece, the owner tests it and reports, Claude
fixes it, commits, and updates this file.

## Tasks

Phase 0:
- [x] Organize folders, `.gitignore`, license, progress log.
- [~] Create a private GitHub repository and push: on hold (owner, November 13, 2026). Owner, November 15: do not
  try to publish to GitHub (no push, no new repository) until the owner says otherwise. Local commits only.

Phase 1 (see master design section 12 for detail):
- [x] 1. Minecraft modding setup.
- [x] 2. Common-language spec: `protocol/ability.md` version 0.1 with a JSON Schema (owner to read it).
- [x] 3. Evaluate existing shout mods: neither reused (`docs/research/shout-mods.md`).
- [x] 4. Shout working through the common language (owner confirmed).
- [x] 5. Sampled Skyrim shout sounds and data (owner confirmed). Still to add: spoken voice (v1.1).
- [~] 6. Effect player: moved to after prototype 5 (compositing may replace it).
- [~] 7. LAN check: postponed; single player first, multiplayer later (always designed for it).
- [x] Spoken shout voice (importer version 1.1): owner confirmed.
- [x] Finish Phase 1: tidy-up review done, tagged `prototype-1`.
- [~] Demo video: moved to after prototype 5, once real visuals exist. No recruiting milestone.

Phase 1b (home-game feasibility, master design section 12):
- [x] 1. Minecraft in background mode behind Skyrim: passed (about 0.4% CPU, 0.2% GPU, 2.3 GB RAM).
  Known issue: 30-second loading screen when entering background mode.
- [x] 2. Skyrim behind Minecraft without a plugin: passed (minimized: 8.2% CPU, 1.4% GPU, 1.8 GB RAM;
  `bAlwaysActive=1` must be in Skyrim.ini).
- [x] 3. Skyrim plugin background mode: passed (plugin 0.3: audio engine paused, 10 fps cap;
  1.5% CPU, 2.3% GPU, 1.9 GB RAM behind Minecraft).
- [x] 4. Results recorded: principle 17 stands; hardware requirement PROPOSED.
  Partly answered: Address Library v13 supports it; CommonLibSSE-GG fork supports 1.7.99.

Steps after Phase 1b (master design section 12):
- [x] 1. Steve-block feasibility test (NPC reactions not yet tested).
- [x] 2. Safe home (followers and horses not yet tested).
- [x] 3. The bridge: owner confirmed every test.
- [~] 4. The portal loop.
  - [x] 4a. Trips and window swapping: owner confirmed, including the pointer fix.
  - [~] 4b. Portals you walk into (both worlds): postponed by the owner.
  - [~] 4c. Stone from Minecraft arrives in Skyrim through the ledger: postponed by the owner.
    Fold in: Minecraft's background return spot is kept only in memory (stranded players are now sent to spawn on
    joining; saving the spot properly is still to do).
- [ ] 5. Avatar rendering (pose streaming, PROPOSED).
  - [x] 5a. Go/no-go test PASSED (owner, November 14, 2026), cost measured, research note `docs/research/avatar-rendering.md`. Was: research and the Skyrim go/no-go test (parked Dragonborn keeps animating, driven from outside, pose read).
  - [x] 5b. Steve in Skyrim, first look (geometry streaming adapted from SkyCraft; lighting polish still to do).
    - [x] 5b-1. Avatar link (owner's test 1).
    - [x] 5b-2. Skyrim draws Steve in place of the player's body (owner confirmed; Y key; simple lighting for now).
  - [x] 5c. Steve moves like Steve: walk, crouch, swim, head and body turning, attack swings, hotbar keys, first-person
    arm and item (owner confirmed November 15, 2026). Still to do in 5b: Skyrim lighting on Steve.
  - [ ] 5e. Being Steve in Skyrim, exactly like Minecraft (owner, November 15, 2026; before 5d). Adapt SkyCraft (MIT).
    - [x] 5e-1 (owner confirmed November 15: HUD, inventory, first- and third-person camera). Input to Minecraft while Steve (keys, mouse, inventory key) and Minecraft's HUD and menus overlaid on
      Skyrim, replacing Skyrim's HUD (SkyCraft: FrameExporter.java, Overlay.cpp, InputBridge.java, Input.cpp).
    - [x] 5e-2. Combat at Minecraft's pace: attacks decided in Minecraft (cooldown, crits, sweeps, item damage), applied
      to Skyrim NPCs; hits taken go to Minecraft health, armour and shield (SkyCraft: ActorProxy, HitActor, PlayerHurt).
      Owner confirmed November 15 ("looks good"; attack cooldown and hurt cooldown checked against Minecraft's rules).
      Shields wait for 5e-5 (right click is still Skyrim's Activate). Left for later (owner, November 15):
      - [ ] Measure the real knockback distance in Skyrim (log where the person is 0.6 s after the push; Minecraft's
        rules give about 2.9 blocks for a normal hit, 5 for a sprint hit). So far only what we asked for is logged.
      - [ ] Show Minecraft's knockback hop and its fast-then-slowing flight (now an even slide along the ground).
      - [ ] No red flash on hits landing during Minecraft's hurt cooldown (Minecraft shows none; knockback already matches).
    - [ ] 5e-3. Sounds: the Dragonborn's own sounds muted; Steve's own sounds from Minecraft (footsteps, hurt, eat, swing);
      Minecraft's world sounds stay off, Skyrim's world sounds stay on. Owner confirmed November 15 except Steve's
      footsteps; footsteps fix built (Skyrim's ground material), owner will test later.
    - [x] Bug (owner, November 15): an object grabbed with right click floats in place instead of following Steve (third person).
      Fixed (`adapters/skyrim/src/SteveGrab.cpp`), owner confirmed November 15.
    - [x] 5e-4 (owner confirmed November 15, on land and in water; left, low priority: sinking a little into rounded tops such as log piles). Minecraft movement (principle 5 changed): Skyrim's collision fed into Minecraft's, the Skyrim character
      moved where Minecraft puts him (SkyCraft: CollisionField, PlayerPuppet, Collision.cpp, SkyCollision.java).
    - [ ] 5e-5. The rest of Steve: hunger and eating, bows, shields, item use; then Skyrim lighting on Steve.
  - [ ] 5d. Dragonborn in Minecraft (sampled body, posed by Skyrim). Next after 5e-3 (owner). Starts with the go/no-go
    test in the Decision Log (November 15): Minecraft blocks as collision in Skyrim's Havok physics for his movement.
    - [ ] 5d-0. Go/no-go test built November 16 (J key in Skyrim, `src/McBlockCollision.cpp`), waiting for the owner.
    - Drawing him in Minecraft (independent of 5d-0's result; plan PROPOSED in `docs/research/avatar-rendering.md` 3.1):
      - [x] 5d-1. Importer samples his base body into `cache/skyrim/avatar/dragonborn.glb` (`--only body`). Checked by
        Claude Code without the game (valid glTF, right size, bends correctly); nothing for the owner to test.
      - [x] 5d-2. Minecraft draws the .glb in place of the player's body, skinned on the CPU (`/dragonborn`, TEMPORARY).
        Owner confirmed November 16 (true size: just under a 2-block door).
      - [x] 5d-G. One method for every character (owner DECIDED November 16): `protocol/avatar-link.md`. All next steps
        follow it.
      - [ ] 5d-3. Skyrim's pose sender and Minecraft's drawer in the shared pose format (section 6); he moves as in Skyrim.
        Built November 16 (Skyrim plugin 0.16, link version 13); waiting for the owner (test 1 in the queue).
      - [x] 5d-4. Risk test PASSED (checked by Claude Code, November 16): the importer builds Steve (and all 358 entity
        models) from the Minecraft install without running the game (`--only steve`).
      - [ ] 5d-5. Steve on the shared method (Minecraft exporter and pose sender, Skyrim drawer); triangle streaming
        stays until the new Steve looks identical.
        - [ ] 5d-5a. Body: Minecraft's pose sender and Skyrim's drawer, with the sampled steve.glb (default skin). Built
          November 16 (Skyrim plugin 0.17, link version 14); N key compares; waiting for the owner.
        - [ ] 5d-5b. Minecraft's live exporter: the player's own skin, armour, held items and the hurt flash, so the new
          Steve matches the old one fully; then the old path is removed.
      - [ ] 5d-6. Appearance descriptions and samplers for worn items (Skyrim armour first); shared surfaces and controls.
      - [ ] Later: the player's own face (OPEN), normal maps and Skyrim-like shading.

Waiting on the owner:
- [ ] Confirm master design 8.1 setup choices (PROPOSED).
- [ ] Decide whether donations for server costs are allowed (section 5, server phase 3).
- [ ] Read the owner's ideas note: recorded in master design 4.12 item 9 (bed) and O23. The file
  "Ideas written by human.txt" is the owner's and is left uncommitted.

## Tests waiting for the owner

The owner's test queue, most important first. Each line says how to test and what to send back; the session entry
named in brackets has the full instructions. Tick a line when the owner has reported on it.

1. [ ] **5d-3 again (fixes from the first test), the Dragonborn copies Skyrim.** First test (November 16): poses arrive,
   maths right (head at 1.72), but only 23 of his 59 bones were in Skyrim's pose, and the rest stayed behind, so fingers
   and feet stretched. Fixed (plugin 0.18): missing bones now follow their parent bone. Steps as before: RP2 2 (Minecraft,
   open a world, F3+P, `/dragonborn`, F5 until you see his front), RP2 3 (Skyrim, outdoor save), U in Skyrim, Alt+Tab to
   Minecraft and watch. Expected: no stretching; hands and feet move with the arms and legs (fingers do not bend yet).
   Then `/dragonborn` again to switch him off. Just say "done": Claude Code reads the logs (they now list the bones).
2. [ ] **5d-5a again, on a trip (N key fixed).** First test: N worked only once (Minecraft took the key while Steve was
   shown; fixed in 0.18), and it was not on a trip, so Steve moved and fought by Skyrim's rules: Claude Code's mistake in
   the steps, not a regression (Minecraft's movement and combat only run on a trip). Steps: RP2 1 (hub), RP2 2
   (Minecraft, open a world), RP2 3 (Skyrim, load a save). In Minecraft type `/bridge portal skyrim`: Skyrim comes to the
   front. Press Y, then F5 for third person. Walk, sprint (Ctrl) and jump, swim, hit something: it should all feel like
   Minecraft again (as in your earlier tests). Press N: the new Steve; same moves. Press N again: the old Steve must come
   back. Expected: both look and move the same (new one: default skin, no held item, no red flash). Screenshots of each,
   then say "done".
3. [x] **5d-4 extra, one drawer for every character (`/dragonborn steve`).** Owner, November 16: "still Steve, just with no
   animations": as expected (the Dragonborn's drawer draws the sampled Steve; nothing poses him in Minecraft). Quick, only Minecraft. In a world:
   `/dragonborn steve`, F5. Expected: Steve exactly as Minecraft draws him (default skin), but built by the importer from
   the Minecraft install and drawn by the Dragonborn's drawer; standing in place with arms straight down. `/dragonborn`
   switches to the Dragonborn, `/dragonborn steve` again switches off. Send a screenshot of each. [Session 2026-11-16 (6)]
4. [ ] **5d-0, Minecraft blocks in Skyrim's physics (J key; go/no-go for 5d).** Only Skyrim (RP2 3 shortcut). Outdoors
   on flat-ish ground, Steve not shown, press J: walk through the lone control block, up the four steps (jump if walking
   fails), onto the platform, around the pillar, into the wall, down the hole; J again removes them. Send what works and
   the Skyrim log ("Block physics test" lines). Do not save with the blocks in place. [Session 2026-11-16, 5d-0]
5. [x] **5d-2, the Dragonborn's body in Minecraft (`/dragonborn`).** Owner, November 16: "it worked; he looks oddly small, but
   does need to fit through a normal Minecraft door" Screenshot in a desert village doorway: the top of his head
   is just under the 2-block door, so he is his true size (1.90 blocks, Steve 1.8); he looks small only beside Minecraft's
   big-headed proportions. Faces the right way, textured and lit. Only Minecraft (RP2 2 shortcut; the hub and Skyrim
   are not needed). Open a world, type `/dragonborn` in chat, press F5 to see yourself. Expected: a chat line "Dragonborn
   body loaded ... 5928 vertices ..." and the Dragonborn (Nord, underwear, default face and hair) standing in place of
   Steve with arms slightly out, textured, lit like the world, turning when you turn. He does not animate yet (walking
   slides him along; that is step 5d-3). Also try: get hurt (red flash), stand in a dark cave and in daylight, look from
   the front and back. `/dragonborn` again switches back to Steve. Send a screenshot or two, and the log line "Dragonborn
   drawn N times in 10 s, X microseconds each" (in `adapters\minecraft\run\logs\latest.log`). [Session 2026-11-16 (3)]
6. [ ] **5e-3, Steve's footsteps.** RP2 shortcuts, trip to Skyrim, Y. Walk on grass, a road, snow, a wooden floor
   indoors, stone. Expected: matching Minecraft footsteps. Send what differs and the Skyrim log ("Steve ground" lines).
   [Session 2026-11-15 late night 6]
7. [ ] **Steve-block test, NPC reactions** (step 1 leftover). K places a block near an NPC: do they walk around it, or
   through it? Low priority.
8. [ ] **Safe home with a follower and a horse** (step 2 leftover). H with a follower nearby, and while riding. Low priority.
9. [ ] **Watch for:** "Steve puppet off/on" every 20 to 40 seconds (seen in the first 5e-2 test). Send the Skyrim log if
   Steve stutters or the controls briefly return to the Dragonborn.

## Sessions

### 2026-11-16 (9): owner's tests of 5d-3 and 5d-5a; fixes (Skyrim plugin 0.18), retests queued

**Owner's tests**
- 5d-3: "his fingers and feet don't move with the body, so the model stretches". Logs: poses arrive (about 600 in 10 s,
  9 microseconds each), maths right (head at 1.72 blocks), but Skyrim's live skeleton has only 50 bones and only 23 of the
  body's 59 joints matched; the other 36 stayed at their rest position in space. The bone list also changes as he draws
  and sheathes (weapon nodes): harmless, the drawer re-matches.
- 5d-5a: (1) combat, swimming, sprint-jump felt like Skyrim: the test was not on a trip, and without a trip Skyrim moves
  Steve; Claude Code's mistake in the test steps, nothing regressed. (2) N worked once (Steve hidden) but not again with
  Steve shown: Minecraft 26.3 lists its F3 debug shortcuts as bindings (F3+N), so Skyrim gave N to Minecraft. The new
  method itself loaded fine (13 of 13 joints, height check 1.95).
- `/dragonborn steve`: passed (earlier entry).

**Fixes**
- Drawer rule (spec section 6), in both drawers (Minecraft `DragonbornMode`/`DragonbornModel`, Skyrim `GltfAvatar.cpp`):
  joints the pose lacks follow their nearest parent joint with their rest offset.
- Skyrim `SteveControls.cpp`: test keys Y, N, J, K, L, H, O, U always stay Skyrim's (unless a Minecraft screen is open).
- Diagnostics: Skyrim logs the bone names it sends (first 3 skeleton versions); Minecraft logs the body bones missing
  from the pose, to find out why fingers and toes are not in the live skeleton.
- Skyrim plugin 0.18, Minecraft mod built. dev-notes pitfalls 13 to 15; `docs/test-keys.md` (new cheat sheet).

**Broken or unknown**
- Fingers will move with the hands but not bend until the live skeleton's finger bones are found (next: read the names).
- Owner's question "is this the best way, the other felt more native": answered in chat: the native feel comes from the
  trip (Minecraft's movement and combat), which the new drawing method does not change.

**Next:** owner retests 1 and 2. Then 5d-5b (live exporter); the owner asked for a Minecraft test-menu button and a Skyrim
help key "if easy" (it is, for those two), after the retests.

### 2026-11-16 (8): owner's tests: /dragonborn steve passed; N key did nothing (Skyrim ran without the plugin)

- `/dragonborn steve`: "still Steve, just with no animations": as expected, passed (one drawer draws both characters).
- N in Skyrim did nothing. Cause found from the files, not the code: `ReadyPlayer2.log` was last written November 15,
  `skse64.log` was empty, and Steam's start time (16:54:29) equals the SKSE loader's. Steam was not open, so Skyrim
  started it, Steam restarted Skyrim, and the restarted Skyrim ran without SKSE and the plugin. Fix:
  `scripts\start-skyrim-test.cmd` (the RP2 3 shortcut) now starts Steam when needed and waits until a user is signed in
  (`HKCU\Software\Valve\Steam\ActiveProcess\ActiveUser` not 0). Dry run checked with Steam open; the "Steam closed" path is
  UNVERIFIED (not tested, to avoid closing the owner's Steam).
- dev-notes: pitfalls 11 (Skyrim without its plugin: how to recognise it) and 12 (sed and awk eat backslashes: edit such
  lines with the editor). Scanned today's files for damaged paths and control characters: none left.

**Next:** owner retries tests 1 and 2 (both games, one sitting). Meanwhile 5d-5b (Minecraft's live exporter).

### 2026-11-16 (7): notes for continuity; 5d-5a, Steve's body on the shared method (built, untested)

**Done**
- Owner: notes must be good enough that clearing never causes regressions. New `docs/dev-notes.md` (building and
  checking each part, this PC's quirks, every pitfall found); `CLAUDE.md` points to it; checking tools kept in
  `scripts/` (`gltf-check`, `pose-check`), not only in the scratchpad; the "Now" summary above rewritten.
- 5d-5a. Minecraft: `StevePoseSender.java` reads every player model part right after Minecraft poses it in the avatar
  capture (the same drawing that feeds the streamed triangles), names it by path, and writes the shared pose (model space,
  glTF axes, blocks) with the appearance file's path (`cache/minecraft/avatar/steve.glb`). New `ModelPartAccessor` mixin.
  Avatar link version 14: a second pose slot, Minecraft to Skyrim, with the appearance path and revision.
- Skyrim plugin 0.17, new `src/GltfAvatar.cpp`: the shared drawer. Loads the announced .glb (cgltf) and its PNG textures
  (stb_image), both new vcpkg dependencies (header-only, MIT); matches bones by name; skins on the CPU into the same
  batches, vertices and textures as the streamed triangles, so `AvatarRender.cpp` draws it unchanged. N key (TEMPORARY)
  switches between the two. Self-check log line: the first mesh's height.
- Checked by Claude Code without the games: both build; the Minecraft test client starts with the new accessor;
  `scripts\pose-check.ps1` shows the sender's maths equals the importer's file in the rest pose (13 bones, 0 difference).

**Broken or unknown**
- Untested in the games. The new Steve has the default skin, no armour or held items, and no red hurt flash (old path
  paints it into vertex colours): 5d-5b. The first-person arm still uses streamed triangles.
- UNVERIFIED: that the player model is the first `PlayerModel` the capture sees each frame (armour layers might also be
  player models; the sender takes the first).

**Next: 5d-5b**, Minecraft's live exporter (protocol/avatar-link.md section 1: your own avatar's appearance exported by
your home game): the player's skin, armour layers, held items, cape, hurt flash. Owner's queue: tests 1 to 3 share one
setup (both games running).

### 2026-11-16 (6): 5d-4, Steve from the Minecraft install (risk test passed)

**Done**
- `importer/minecraft-models/ModelDump.java`: run with the player's Minecraft game file and its libraries (class path built
  from the version's `.json`), it starts Minecraft's registries (as its data tools do) and asks Minecraft's own model list
  for every entity model: 358 models of 26.2 in 0.15 s, none failed. It also asks the player renderer for its resize
  (0.9375), by calling the renderer's scale method on an object made without its setup (UNVERIFIED that this keeps
  working in later versions; the live exporter of 5d-5 does not need it).
- Importer `MinecraftModelSampler.cs` (`run-importer.cmd --only steve`): builds `cache/minecraft/avatar/steve.glb` from
  "minecraft:player#main": 13 bones (one per model part, named by path), 72 faces, the default skin from the game file
  with nearest filtering.
- Checked by Claude Code without the game: valid glTF; 1.875 blocks plus the hat layer; textured preview is exactly Steve;
  bending the arm, head and leg turns them at the shoulder, neck and hip with the outer layers following.
- Found and fixed on the way: Minecraft's 1.501-block model shift had cancelled out of the bone positions, putting every
  pivot at the feet (rest pose still looked right).
- Minecraft's drawer: `/dragonborn steve` (TEMPORARY) draws the sampled Steve with the same drawer as the Dragonborn;
  each body gets its own texture names.

**Broken or unknown**
- The launcher install here has Minecraft 26.2; the mod runs 26.3 (from Loom). The tool takes whichever is installed;
  the player's own skin is not sampled (it is the player's data: sent by the live exporter, 5d-5).
- The tool runs from source with the project's JDK; for players it must become a compiled jar using the launcher's Java.

**Next: 5d-5**, Steve on the shared method: Minecraft's live exporter and pose sender, and Skyrim's drawer (CPU skinning
into the triangle drawing it already has). Today's Steve stays until the new one looks identical.

### 2026-11-16 (5): 5d-3, the Dragonborn's pose from Skyrim (built, untested)

**Done**
- First pose sender and drawer of the shared method (`protocol/avatar-link.md` section 6). Avatar link version 13: a
  pose slot (newest pose only, sequence rule as the visit state) and a `wantPose` flag (Minecraft to Skyrim).
- Skyrim plugin 0.16, new `src/PoseSender.cpp`: while Minecraft wants it, every frame walks the third-person skeleton
  (every named node under the actor's 3D root, as 5a did), converts each to the character's model space in glTF axes and
  metres, and writes translation, rotation (quaternion) and scale, with the names whenever the bone list changes. Lifts
  the background frame cap while sending. Log: "Pose sender: N poses in 10 s, B bones, X microseconds each".
- Minecraft: `AvatarLink.readPose`; `DragonbornMode` asks for the pose while `/dragonborn` is on, matches bones by name
  once, poses the body each frame (rest pose when Skyrim is not running), and logs a self-check of the maths on the first
  pose (median bone turn from rest, head height).
- Spec updated: bones are matched by name (names sent with a skeleton version), not by order.
- Both build. Not run: needs both games and a save.

**Broken or unknown**
- UNVERIFIED: the rotation convention (the self-check line catches a mirrored or transposed result); that bone transforms
  are complete when the frame hook runs (if poses look one frame late or jittery, read them after the actor update
  instead, as 5a did).
- He animates in place: where he stands and faces in Minecraft is still Steve's. Moving him is 5d's movement half
  (depends on the 5d-0 result).

**Next:** owner test 1 in the queue. Meanwhile, without the owner: 5d-4 (can the importer build Steve's shapes from the
Minecraft install).

### 2026-11-16 (4): 5d-2 confirmed; one method for every character (DECIDED)

- Owner test of 5d-2: works; "he looks oddly small". Screenshot in a doorway: the top of his head is just under the
  2-block door, his true size (1.90 blocks; Steve is 1.8). He only looks small beside Minecraft's big-headed shapes.
- Owner's decisions: build for many games from the start (no redone work); 3D games only for now.
- Owner's concern: two ways of carrying characters (triangles for Steve, skeleton poses for the Dragonborn). Decided
  (owner, "sounds good go ahead"): one method for every character, `protocol/avatar-link.md` version 0.1: appearance
  file (glTF) plus appearance description (the game's own item IDs, so thousands of armours need no lists) plus pose
  stream. Your own avatar is exported live by your home game (keeps the exact Steve); others are built by each viewer's
  sampler. One drawer per visited game. Master design 4.4 item 1b; O21 resolved; Decision Log.
- Task list reordered (5d-3 to 5d-6). Today's Steve keeps working until the new method matches him.

**Next: 5d-3**, the Dragonborn moving in Minecraft with Skyrim's pose in the shared format. Hard engineering: stay on
the strongest model. The importer's .glb needs two small changes to match the spec (material flags in `extras.rp2`,
body and head parts as separate files), done with 5d-3 or 5d-6.

### 2026-11-16 (3): 5d-2, the Dragonborn drawn in Minecraft (built, untested)

**Done**
- Minecraft mod, new `client/dragonborn/`: `DragonbornModel` reads `cache/skyrim/avatar/dragonborn.glb` with jglTF (MIT,
  bundled in the mod jar with Jackson) and uploads its textures; `DragonbornRenderer` skins the body on the CPU every
  frame and submits it through Minecraft's normal entity drawing (`submitCustomGeometry` with the entity cutout render
  type; triangles sent as quads with the last corner repeated); `DragonbornMode` is the TEMPORARY `/dragonborn` command;
  `LivingEntityRendererMixin` draws him in place of the local player's body. Pose: the skeleton's rest pose for now.
- Checked without the game: the mod builds; the hooked method's signature matches Minecraft 26.3; a plain-Java check
  with jglTF reads all 5,928 vertices (bone indices in range, weights sum to 1, rest-pose skinning moves nothing); the
  test client starts to the title screen with no hook errors (started and closed by Claude Code, no input sent).

**Broken or unknown**
- Untested in a world. UNVERIFIED: which way he faces (if he faces backwards, one sign in `DragonbornRenderer`), whether
  the hair's see-through parts look right (Minecraft's cutout keeps pixels above 10% alpha; Skyrim's hair uses about
  50%), texture shimmer at a distance (no mipmaps yet), the per-frame cost (logged every 10 s).
- Only the local player; first person still shows Steve's arm; no armour, held items, name tag changes or sleeping and
  swimming poses.

**Next:** 5d-3, Skyrim streams the Dragonborn's pose over the avatar link (5a's skeleton read) and Minecraft poses him with
it. Owner's queue: test 2 above.

### 2026-11-16 (2): owner away; ideas recorded, test queue, 5d-1 (the Dragonborn's body as glTF)

**Done**
- Owner cannot test today. Added "Tests waiting for the owner" above, so tests pile up in one place.
- Owner's ideas note: the bed idea is recorded (master design 4.12 item 9, O23, OPEN); the knockback idea was already
  built in 5e-2.
- 5d research: ArmorStand is archived (March 2026), Minecraft 1.21.8 only, and its author advises against reusing its
  renderer, so 5d gets its own small renderer (skinned on the CPU, drawn as a normal entity). Because other players'
  avatars must be rebuilt from each viewer's own install (principles 16 and 18), the body comes from the importer, not
  from a copy of one player's files. Recorded as PROPOSED (research note 3.1, Decision Log, 11.3).
- 5d-1, importer `BodySampler.cs` (`run-importer.cmd --only body`): race skin and default head parts from the load order,
  NiflySharp for the meshes, BCnEncoder.Net for textures, SharpGLTF (new, MIT) writes `dragonborn.glb`. Result for the
  test character (Nord male): 9 meshes, 5,928 vertices, 8,994 triangles, 59 bones used, 7 textures, 11.5 MB.
- Answered 5a's open question: Skyrim's skeleton has 99 nodes, 67 of them "NPC" bones, including fingers and toes.
- Checked without the game: the file loads and validates in SharpGLTF; he is 1.90 blocks tall with feet at 0; a
  throwaway preview (scratchpad, not committed) showed the assembled body and bending bones deforming cleanly.

**Found on the way**
- Skyrim binds body parts with the skeleton in its rest pose but hair, eyes and mouth with the head at the origin; the
  converter moves each mesh into the rest pose so each bone has one bind matrix (self-check per mesh, all 0).

**Broken or unknown**
- Not yet sampled: worn armour, the player's own face and skin tone (5d-4 and OPEN), real body weight (default 50),
  normal maps. UNVERIFIED: modded bodies (CBBE and similar) and beast races (tails) through the same path.

**Next: 5d-2, Minecraft draws the .glb** (still nothing to test until it is built). Owner's queue: "Tests waiting
for the owner" above.

### 2026-11-16: step 5d-0, go/no-go test of Minecraft blocks in Skyrim's physics (built, untested)

**Done**
- Owner: footsteps fix to be tested later; move on to 5d.
- How 5d moves the Dragonborn (principle 5, mirror of 5e-4): Skyrim's own movement runs, and Minecraft's solid blocks
  around his place in Minecraft are surfaces in Skyrim's character physics. Adapted SkyCraft's DigPhysics method
  (`third_party/skycraft.md`): every character's Havok proxy calls its listener's ProcessConstraintsCallback each update;
  nearby solid blocks are added there as the planes Havok would make for them. It hooks the function table (CommonLib
  resolves it per version), so SkyCraft's 1.7.104 addresses do not matter on our 1.6.1170. Only nearby blocks are
  looked at, so a whole Minecraft landscape costs the same as a few blocks, given a fast "is this block solid" lookup.
- Skyrim plugin 0.15, new `src/McBlockCollision.cpp` with a TEMPORARY test: J builds invisible test blocks in front of
  the player (four one-block steps, 3 wide, up to a floating 13 x 13 platform with a 2 x 2 hole, a 3-high pillar and a
  2-high wall at the far edge), J again removes them. Every 5 seconds (while input arrives) the log reports physics
  updates, planes added, the time taken, and the player's feet against the platform top ("standing" or "in the air").
- Builds.

**Broken or unknown**
- Untested. Open questions the test answers: can Skyrim's movement step up a one-block (70 unit) step, or must he jump
  (Minecraft terrain is full of them; if he must jump, that is Skyrim's rule, but it changes how 5d feels); does he stand,
  walk and jump on the platform without shaking; do the hole, pillar and wall work; the cost per update.
- Not covered by the test: the camera (it can pass through the blocks), Skyrim's land rescue (characters below Skyrim's
  land are lifted onto it; the test platform floats above it), NPCs also stand on the blocks.

- Owner: "it will be hard to test if it's invisible". Built: each test block is shown with the Steve-block test's stone
  block (sampled Minecraft texture), its own collision switched off (Skyrim's non-collidable physics layer and the
  collision-disabled flag); one extra control block beside the second step is shown with nothing in the physics (walking
  through it proves the shown blocks hold no one up themselves). J removes them all. Do not save with them in place
  (after a load they may get their collision back). Needs the importer's plugin (as the K test).

**Next: owner test of 5d-0.** Only Skyrim is needed (RP2 3 - Skyrim test shortcut installs the new plugin). Outdoors on
open, flat-ish ground, with Steve not shown, press J. First walk into the lone control block beside the steps: you
should pass through it. Walk forward: try to walk up the four steps (then jump up them if
walking does not work), walk out onto the platform past where the ground falls away, walk around the pillar, into the
wall, and drop through the hole (2 by 2, in the middle of the platform). Press J again to remove it. Report what works
and what does not, and send the Skyrim log ("Block physics test" lines). Pass: he stands, walks and jumps on blocks he
cannot see, bumps into the pillar and wall, falls through the hole, with no shaking or crash.

### 2026-11-15 (late night, 6): 5e-3 owner test 1, Steve's footsteps (fix built, untested)

**Owner test 1:** "all worked as you said except I can't hear Steve's footsteps."

**Cause and fix**
- Minecraft plays a footstep for the block under the player and nothing over air; in Skyrim there is only air under
  Steve (he stands on Skyrim's triangles). Fix, adapted from SkyCraft's digging materials (`third_party/skycraft.md`):
  Skyrim (`src/SteveGround.cpp`) sends what he stands on each frame in its visit state (new `groundMaterial` field, at
  +56): the material its own character physics uses for the Dragonborn's footsteps, else the land texture there, turned
  into SkyCraft's Minecraft block kind (grass, dirt, stone, snow, sand, planks, metal...). Minecraft
  (`EntityStepSoundMixin`, `visit/SkyrimGround`) uses that block where it found air, so Minecraft's own footstep rules
  pick the sound (grass on grass, planks on wooden floors). No blocks are placed.
- Both build. Log: "Steve ground: Skyrim material ... -> Minecraft kind N" each time the ground changes.

**Broken or unknown**
- Untested. UNVERIFIED: that `surfaceMaterial` follows the hidden body's ground (it follows Steve); if the log always
  says "land texture", the controller value is not being set.
- Not covered: Minecraft's landing thud after a fall (it reads the block itself), and other players hearing his steps.

**Next: owner test.** Walk on grass, a road, snow, a wooden floor indoors and stone. Expected: Minecraft footsteps that
match. Send what differs and the Skyrim log. Then 5d.

### 2026-11-15 (late night, 5): step 5e-3, sounds (built, untested)

**Done**
- Owner's order decision recorded (5e-3, then 5d; Decision Log).
- Skyrim plugin 0.14, new `src/SteveSounds.cpp`: while Steve is shown, every sound Skyrim attaches to the player's body
  (`BSSoundHandle::SetObjectToFollow`, intercepted with Detours) is turned down to silence: the Dragonborn's footsteps,
  grunts and pain voice, armour, splashes. Sounds placed in the world stay. Log: "Steve sounds: N sounds of the
  Dragonborn's body muted in 10 s".
- Minecraft, `SoundManagerMixin`: while Steve is in Skyrim, Minecraft plays only its "Players" sounds (Steve's
  footsteps, hurt, eating, swings, hits, splashes, pick-ups, armour) and menu clicks; music, weather, ambience, blocks and
  creatures stay off. Its listener already follows Steve's camera every frame (Camera.update runs outside world drawing).
- Both build.

**Broken or unknown**
- Untested. UNVERIFIED: that all of the Dragonborn's body sounds are attached to his body (footsteps might be placed at
  the foot instead; then the log count stays low and they are still heard); that `SetVolume(0)` is not raised again later.
- Minecraft's volume sliders apply to Steve's sounds; Skyrim's apply to the world.

**Next: owner test of 5e-3.** RP2 shortcuts, trip to Skyrim, Y. Walk, sprint, jump, swim, take a hit, eat, swing and hit
something, open the inventory. Expected: Minecraft's footsteps and sounds for Steve, none of the Dragonborn's footsteps,
grunts or armour clinks; Skyrim's world (wind, water, birds, enemies' weapons and voices) still heard; no Minecraft music
or rain. Send what differs and the Skyrim log. Then 5d.

### 2026-11-15 (late night, 4): 5e-2 confirmed; order review

- Owner test 2: "looks good". Fact-checked with the owner: clicking as fast as you like and the short wait before the
  same enemy can be hurt again are Minecraft's attack cooldown and hurt cooldown, so they are correct. The knockback
  strengths in the log match Minecraft (0.4 a hit, 0.7 a sprint hit); three details noted for later in Tasks (5e-2).
- Order review (Claude Code's recommendation, waiting for the owner): finish 5e-3 (sounds, small), take only shields from
  5e-5 now, then move to the big unknowns before more polish: the 5d go/no-go test (Minecraft blocks as Skyrim collision
  for the Dragonborn's movement, Decision Log November 15), then choosing the Skyrim multiplayer layer (step 6), which
  could change how the puppet, health refund and hits are built. Principle: biggest unknowns first.

### 2026-11-15 (late night, 3): 5e-2 owner test 1 and fixes (built, untested)

**Owner test 1:** (1) Steve took no damage when attacked ("invincible"); (2) jump-attack crits stun enemies in
Skyrim, too strong: crits should only do more damage; (3) Steve should get Minecraft's knockback when hit; (4) people he
hits should get the knockback he causes in Minecraft, except very large enemies; (5) the red hurt flash, only on Steve
when hit and on enemies he hits.

**Findings and fixes**
- (1) The logs show every Skyrim hit reached Minecraft and was refused: the test world "New World (1)" is on Peaceful,
  and Minecraft cancels mob-attack damage on Peaceful (fall damage still works, as seen before). Fix: our own damage types
  (`data/readyplayer2/damage_type/skyrim_*.json`, with Minecraft's tags for projectiles and magic) that are never scaled by
  Minecraft's difficulty, since Skyrim's difficulty already scaled the hit. Death messages say "in Skyrim".
- (2) Skyrim's stagger and its critical and power-attack flags are no longer used; crits keep Minecraft's 1.5x damage.
- (3) Comes with (1): Minecraft's own hurt rules now run, which knock Steve back from the attacker (and flash him red).
- (4) `SkyrimActorEntity` adds pushes up as Minecraft does; Skyrim (`SteveCombat.cpp` Knockback) works out Minecraft's
  knockback flight and pushes the person through Skyrim's character physics for that time (`Actor::ApplyCurrent`). Size
  stands in for knockback resistance: full up to 2.5 blocks tall, none from 4 blocks (PROPOSED). The hop is not shown yet.
- (5) Steve's red flash was already in his body export (from SkyCraft); it never showed because he was never hurt. People
  he hits flash red for half a second (Skyrim's effect-shader fill colour, as CommonLib's TintScenegraph sets it).
- Also seen: his hits did 0.2 to 1.0 Minecraft damage: an empty hand (fist 1) and clicking faster than the attack cooldown,
  which is Minecraft's rule. A sword does more.

**Broken or unknown**
- Untested. UNVERIFIED: that `ApplyCurrent` moves people Skyrim's AI is walking (the log says "knockback on ..." and
  whether Skyrim refused it); how the red fill looks (strength 0.5 is a guess to tune).
- Still from the first test: "Steve puppet off/on" every 20 to 40 seconds with no reason in the log (worth a look later).

**Next: owner test 2.** Same as before, ideally with a sword. Expected: Skyrim's hits take hearts and knock Steve back, he
flashes red; enemies he hits flash red and slide back about 3 blocks (more on sprint hits), with no stun on crits; big
creatures barely move. Send what differs and both logs.

### 2026-11-15 (late night, 2): step 5e-2, combat at Minecraft's pace (built, untested)

**Done**
- Adapted SkyCraft's combat (`third_party/skycraft.md`). Avatar link version 12 adds an actor table (Skyrim's people within
  48 blocks of Steve) and an event ring (Minecraft to Skyrim).
- Skyrim plugin 0.13, new `src/SteveCombat.cpp`, active while Minecraft moves Steve: lists nearby people; lands Minecraft's
  hits through Skyrim's own melee hit code (stagger on crits and sprint hits, blood, pain sounds, crime, the person fights
  back); refunds every hit on Skyrim's player and sends it to Minecraft; keeps the player essential (Skyrim cannot kill him);
  holds Skyrim's under-water timer at 0 so only Minecraft's air drowns him. The left mouse button now goes to Minecraft
  while it moves Steve (`SteveControls.cpp`).
- Minecraft: `combat/SkyrimCombat` and `SkyrimActorEntity` (server side: an invisible, hittable stand-in per person, owned
  by that visitor), `CombatPayloads` (messages through the server, so a real server works too), `ServerPlayerCritMixin`,
  client `visit/SkyrimPeople` (passes the list, places the stand-ins exactly each frame, passes hits and death on).
- Damage as a share of standard health (20 and 100): a Minecraft hit counts 5 times in Skyrim, a Skyrim hit a fifth in
  Minecraft. Death while visiting: Minecraft's death is skipped (health restored, Minecraft's death message, items kept) and
  Skyrim moves him back to where Minecraft first moved him this visit. Master design 4.12 item 8, PROPOSED (SkyCraft instead
  kills the Skyrim player, which reloads the Dragonborn's save).
- Both build. The new mixin is only checked when Minecraft starts.

**Broken or unknown**
- Untested. UNVERIFIED: the hidden Dragonborn's own armour and Skyrim's difficulty still shrink hits before they are measured
  and sent to Steve (the log shows Skyrim damage per hit); `underWaterTimer` being Skyrim's breath clock; the return move
  working in exteriors (`MoveTo_Impl` with the remembered cell).
- Minecraft can hit people through Skyrim's walls (its crosshair does not see Skyrim's collision; SkyCraft's SkyClip, later).
- Not yet: shields (right click is Skyrim's Activate), the defense cap (4.12 item 3), bows hitting Skyrim's ground, lava,
  explosions, Skyrim items lost on death. If the owner saves Skyrim while Steve is shown, the "essential" flag may be saved.

**Next: owner test of 5e-2.** Start everything with the RP2 shortcuts, travel to Skyrim (`/bridge portal skyrim`), press Y,
find someone hostile (a bandit camp, or a wolf near Riverwood), and fight with a Minecraft sword. Expected: Minecraft's
attack-cooldown bar, swing and crits; the enemy flinches, bleeds, staggers on crits and sprint hits, fights back; their hits
take Minecraft hearts (less with Minecraft armour); dying shows Minecraft's death message and puts Steve back where he
arrived, with no Skyrim death or reload. Send what differs and both logs (Skyrim: Documents\My Games\Skyrim Special
Edition\SKSE\ReadyPlayer2.log; Minecraft: adapters\minecraft\run\logs\latest.log). Lines start "Steve combat" (Skyrim) and
"Skyrim combat" (Minecraft).

### 2026-11-15 (late night): the floating grabbed-object bug (owner confirmed)

**Done**
- New `adapters/skyrim/src/SteveGrab.cpp`. Skyrim holds a grabbed object with "mouse springs" (Havok pulls that drag a
  point on the object towards a target point). While Steve is shown, the plugin now sets that target itself every frame,
  after Skyrim's player update and again after the camera is placed: Steve's eyes plus his look direction times a hold
  distance (taken when the grab starts, kept between 1 and 3 blocks). That is Skyrim's first-person grab rule, aimed
  from Steve instead of from Skyrim's hidden body and camera.
- Logs (Skyrim log): "Steve grab: holding ..." when a grab starts; once a second while holding, how far Skyrim's own aim
  was from Steve's (shows what was wrong; the cause is UNVERIFIED until the test).
- Builds.

**Broken or unknown**
- Untested. If the object still does not follow, the "Steve grab" lines say whether the code ran at all.

**Owner test (November 15): "all worked well". Bug fixed.** Log: four grabs, held 1.9 to 2.2 blocks in front of Steve,
no errors. The once-a-second "Skyrim aimed" reading was always within 0.1 block of Steve's target, which only means it
read back our own previous write (Skyrim's aim is rewritten before or inside the camera update, which we then
override); the original cause stays UNVERIFIED, but it no longer matters.

**Next:** 5e-2, combat at Minecraft's pace (read SkyCraft's ActorProxy, HitActor, PlayerHurt first).

**Was: owner test.** Start with the RP2 shortcuts, travel to Skyrim, press Y, hold right click on a small object (a
plate, a basket), then turn and walk, in third person and in first person. Expected: the object stays in front of Steve
where he looks, and drops when you let go. Send what differs and the Skyrim log (Documents\My Games\Skyrim Special
Edition\SKSE\ReadyPlayer2.log). Then 5e-2 (combat).

### 2026-11-15 (night): step 5e-4, water for Steve in Skyrim (owner confirmed)

**Done**
- Adapted SkyCraft's water grid (`third_party/skycraft.md`). Skyrim plugin: every third frame `StevePuppet.cpp` asks
  Skyrim for the water height over the 16 x 16 block columns around Steve (each column's cell lookup) and writes it to
  shared memory (avatar link version 11; the grid sits in the visit area, `kOffVisit + 0x200`).
- Minecraft: `SkyrimWater` (main code, so the built-in server's copy of Steve runs out of air and drowns too) and two
  mixins, `EntityFluidInteractionMixin` and `EntitySwimMixin`: wherever the away dimension has air below Skyrim's water
  surface, entities treat it as Minecraft water (swim, float, sprint-swim, air bubbles, drowning, splashes). No blocks
  change. `SteveVisit` refreshes the map each tick while Minecraft moves Steve and clears it otherwise.
- Logs: Skyrim says "Skyrim water near Steve" / "no Skyrim water near Steve" (with the surface height); Minecraft says
  "Steve visit: in / out of Skyrim's water" (feet, surface, air).
- Both build. The mixins are only checked when Minecraft starts.

**Broken or unknown**
- Untested. UNVERIFIED: that Skyrim's cell water lookup also finds placed water (some rivers and ponds are separate water
  objects at their own height); if Steve walks along a river bed, the Skyrim log line will show "no water".
- Skyrim may still count its own breath while Steve is under water (its hidden body is under water too); Steve's
  Minecraft air (about 15 seconds) should run out first. If Skyrim health drops under water, that is the cause.
- On a real (not single-player) server Steve swims but does not drown yet (the server has no Skyrim link).
- Left out: placed Minecraft water flowing over Skyrim's ground (SkyCraft's FlowingFluidMixin), the log-pile sinking.

- Owner, first water run: stuck on "Loading terrain" again (Minecraft came to the front when tabbing to Skyrim). The full
  error was in the log this time: the previous session had ended mid-trip, so the player joined inside the away dimension,
  and the rescue moved them to spawn *during* the join. That left the server's chunk tracking broken, and the trip's
  move then failed ("chunkPlayers is null" in DistanceManager.removePlayer). This is also the earlier unexplained
  `/rp2 background on` failure. Fixed (untested): the rescue now waits 5 ticks after joining (`BackgroundMode.tick`).
  Still to do: save the return spot properly (task 4c note), so a closed trip brings the player back to where they were.

- Owner test (November 15): "everything worked so far, no bugs found": the trip works again after the rescue fix (log:
  rescued at join with no error), and Steve swims in Skyrim's water (Skyrim log: water found near Steve).
  **5e-4 finished.**

**Next:** the floating grabbed-object bug, then 5e-2 (combat at Minecraft's pace).

**Was: owner test of water.** Start with the RP2 shortcuts, travel to Skyrim (`/bridge portal skyrim`), press Y, walk
into a lake or river. Expected: Steve slows and floats as in Minecraft water; Space swims up; sprinting under water
sprint-swims; air bubbles appear on Minecraft's HUD and he takes drowning damage when they run out; he climbs out at the
shore. Send what differs and both logs (Skyrim: Documents\My Games\Skyrim Special Edition\SKSE\ReadyPlayer2.log;
Minecraft: adapters\minecraft\run\logs\latest.log). Then the grabbed-object bug and 5e-2.

### 2026-11-15 (evening): step 5e-4, Minecraft movement for Steve in Skyrim (owner test 1: mostly good)

**Done**
- Read SkyCraft's movement code (Collision.cpp, Game.cpp, SkyCollision, TriCollider, SkyClient; the names CollisionField and
  PlayerPuppet in the plan were SkyCraft's design-doc names) and adapted it (`third_party/skycraft.md`).
- New "away" dimension (`readyplayer2:away`, 2048 blocks tall, y -1024 to 1023), where a trip now parks Minecraft's player
  (PROPOSED, Decision Log). Its coordinates are Skyrim's (1 block = 70 units), so Steve can stand where Skyrim's player is.
  The old "limbo" stays registered only so a player saved inside it is still rescued.
- Avatar link version 10 (shared memory now about 196 MB): a visit state each way and a collision ring.
- Skyrim plugin 0.12: `SkyrimCollision.cpp` sends Skyrim's collision (Havok shapes) around Steve as triangles, 8-block
  regions, nearest first, nearby ones again every second (doors). `StevePuppet.cpp`: the teleport handshake (Skyrim says
  where Steve is after doors, loads and fast travel; Minecraft puts him there and waits for the ground), the puppet (Skyrim's
  player set every frame to Minecraft's position, interpolated between Minecraft's 20 ticks a second on Skyrim's clock),
  Skyrim takes over for furniture, horses, kill moves; Minecraft's crouch becomes Skyrim's sneak. While Minecraft moves him,
  his movement keys go to Minecraft (`SteveControls.cpp`); the view key stays Skyrim's. Steve is drawn, and the third-person
  camera placed, at Minecraft's position for him.
- Minecraft: `SteveVisit` (follows Skyrim's teleports, holds Steve until the ground has arrived, turns him with Skyrim's
  camera, reports each tick), `SkyrimCollision`/`SkyrimCollider`/`TriCollider` (his movement collides with the triangles),
  mixins: `EntityCollideMixin`, `PlayerEdgeMixin` (crouching does not freeze at "edges" while away),
  `MinecraftServerFlightMixin` (no flying kick while someone is away), `WaitingForPlayerChunkMixin` (in background mode the
  "Loading terrain" screen no longer waits for a chunk that is never drawn: likely the Phase 1b 30-second loading screen).
  A new message `VisitPlacePayload` asks the server to move the player inside the away dimension (works on real servers too).
  Steve's walk, crouch, head and body come from Minecraft itself while it moves him.
- Both build. Mixins and the new dimension are only checked when Minecraft starts.

**Broken or unknown**
- Untested. Risks: the new dimension file might be refused (Minecraft would then say so when the world loads); a mixin
  target could be wrong (Minecraft refuses to start, the log says which); Havok shape reading could miss some objects
  (Steve walks through them; the Skyrim log names shape types it could not read).
- Only on a trip: with the Y key alone (no trip), Skyrim still moves Steve.
- Not yet: Skyrim's water (Steve walks along lake beds instead of swimming; SkyCraft's water grid, next), NPCs are not solid
  to Steve, dropped items fall through Skyrim's ground (voxels, 5e-5), mouse sensitivity is Skyrim's, scripted scenes are
  not detected as takeovers, Minecraft's view bob, first-person eye height is Skyrim's.
- Multiplayer note: the server takes the client's word for Steve's position while away (no Skyrim ground on the server).

**Owner test 1 (November 15):** mostly good. Walking, jumping, fall damage (Minecraft hearts) and going through a door
work. Findings: (1) sprint feels too slow, though sprint-jumping is faster (so sprint is probably on; Minecraft's sprint
also widens the view, which Skyrim's camera did not do, and its 5.6 blocks/s is about Skyrim's run). Built (untested):
Minecraft's field of view (its setting times its sprint and speed modifier, computed as its camera would) goes to
Skyrim's camera while Minecraft moves Steve; a 10-second log line gives his speed, how often he sprints and his food
(sprinting needs food above 6). (2) Enemy hits take Skyrim health, not hearts: expected, that is 5e-2. (3) Jumping onto a
log pile sinks him into it a little before he is pushed out: SkyCraft's collider looks for ground only under a small
circle at the centre of his feet, so with half his feet over a rounded top he sinks until the walls push him out
(known, low priority). (4) Water no longer swims (owner): since Minecraft moves him, Skyrim's water is unknown to
Minecraft; SkyCraft's water grid is next.
- Owner, also from test 1: (5) dying in Skyrim as Steve gave Skyrim's death and reload of the last save: expected until
  5e-2 (hits still go to Skyrim's health). (6) Jumping in first person bobbed the view wrongly: Skyrim still animates
  its hidden body (jump, fall) and its first-person camera rode that body's head. Built (untested): in first person the
  camera sits at Steve's eye height above Minecraft's feet (`SteveCamera.cpp`), easing when he crouches, as in Minecraft.
- Owner, next run: Minecraft started at 9 fps and the trip got stuck on "Loading terrain" without swapping to Skyrim.
  Causes (from the logs): (a) background mode changed the player's own settings (frame cap 10, no pause on lost focus) and
  only put them back at the end of a trip; the previous session closed mid-trip, so `options.txt` kept `maxFps:10`
  (a Phase 1b bug, first seen now). Fixed (untested): the cap and the no-pause rule are applied by mixins
  (`FramerateLimitMixin`, new `PauseWhileAwayMixin`); settings are never changed. (b) `/rp2 background on` failed after
  moving the player ("an unexpected error", no stack trace in the log), so the client never entered background mode, the
  loading screen waited its 30 seconds and the hub did not swap. Cause unknown: the command and the move now log the full
  error, and the client is switched over even if the move fails. The owner's `options.txt` was put back to Minecraft's defaults (maxFps 120, inactivity limit "afk", pause on lost focus on); backup `adapters/minecraft/run/options.txt.bak-2026-11-15`.
- Owner test 2 (November 15): "looks amazing". Confirmed: the trip works again, Minecraft runs at full speed before it,
  sprinting (log: up to 70% of ticks sprinting, about 5.2 blocks/s, field of view 70 -> 80 as in Minecraft) and jumping in
  first person. The failure of `/rp2 background on` did not happen again (cause still unknown; it is logged in full now).
  **5e-4 movement confirmed on land.** Left for 5e-4: water (next), the log-pile sinking (low priority).
- The owner's claude.ai scaling review is recorded in MASTER_DESIGN.md (Decision Log; 11.4 criteria 8 to 13; 4.8 item 4).

**Next:** water (SkyCraft's water grid: Skyrim sends the water surface around Steve, Minecraft swims in it),
then the grabbed-object bug and 5e-2.

**Next: owner test of 5e-4.** Start everything with the RP2 shortcuts, travel to Skyrim (`/bridge portal skyrim` in
Minecraft), press Y in Skyrim. Expected: a moment's pause, then W A S D, Space, Shift, Ctrl move Steve with Minecraft's
speed and jump height; sprint-jumping works; slopes and stairs are walkable, walls stop him; falling far hurts his
Minecraft hearts; crouching works and Skyrim's stealth eye appears; doors work and he arrives on the other side. Send
screenshots and both logs if anything is off (Skyrim: Documents\My Games\Skyrim Special Edition\SKSE\ReadyPlayer2.log;
Minecraft: adapters\minecraft\run\logs\latest.log). Then the floating grabbed-object bug, water, 5e-2.

### 2026-11-15 (afternoon): step 5e-1, Minecraft's HUD and keys while Steve is in Skyrim (owner test 1: mostly good)

**Done**
- Read SkyCraft's overlay and input code (FrameExporter, InputBridge, Overlay.cpp, Input.cpp) and adapted it
  (`third_party/skycraft.md`). Minecraft sources for checking: `gradlew genSources`, unpacked in the scratchpad.
- Avatar link version 7 (both sides; shared memory now about 164 MB): Skyrim reports whether it is in front and its
  picture size; an input ring (Skyrim to Minecraft); a triple buffer for Minecraft's HUD picture (Minecraft to Skyrim).
- Minecraft mod: `SkyrimControls` switches on while Skyrim shows Steve and is in front. Then Minecraft acts focused
  (`WindowFocusMixin`), never moves the real pointer (`InputConstantsMixin`), draws no world, no vignette, runs at
  120 fps or more (`FramerateLimitMixin`), sizes its window to Skyrim's picture (put back afterwards), plays Skyrim's
  keys and mouse into its own handlers (`SkyrimInput`) and sends its HUD every frame (`OverlayExporter`).
  `AvatarStream` now uses Skyrim's front flag (Minecraft's focus is faked); the old hotbar-number link is gone, since
  1-9 now arrive as real keys.
- Skyrim plugin 0.11: `SteveControls.cpp` routes input (PROPOSED key split): Skyrim keeps W A S D, Space, Ctrl,
  Shift, Alt, Caps Lock, F, mouse look and mouse buttons, Esc, ~, J, M, F5, F9 and our test keys (Y U O H K L);
  Activate moves from E to G; P opens Minecraft's pause menu; every other key and the mouse wheel are Minecraft's; with
  a Minecraft screen open, everything is Minecraft's (pointer drawn by Skyrim). A key belongs to whoever got it when
  it went down. Skyrim's health, magicka, stamina, charge meters, arrow count and crosshair are hidden; compass,
  activation prompt and enemy health stay. `Overlay.cpp` draws Minecraft's HUD over Skyrim in Present, with the
  crosshair in Minecraft's invert blend. Test keys ignore keys that are Minecraft's (typing in chat is safe).
- Owner's claude.ai review recorded in master design 4.4 items 1b to 1d (PROPOSED): "body once, pose per frame" for
  every avatar, overlays only for 2D personal screens, two efficiency items; Claude's caveat recorded with it.
- Both build (Minecraft `gradlew build`, Skyrim `build.cmd`). Mixins are only checked when Minecraft starts.

**Broken or unknown**
- Untested. Risks: a mixin target name could be wrong (Minecraft would refuse to start; the log says which);
  resizing Minecraft's window might bring it forward or fail if it is maximized; Skyrim's HUD paths are vanilla ones
  (SkyUI may differ); with Minecraft full screen the HUD is stretched and the pointer is off.
- Movement keys still move Skyrim's character (5e-4), attacks are still Skyrim's (5e-2).

**Owner test 1 (November 15):** HUD and inventory work over Skyrim. Problem: Steve's third-person view is far more
zoomed in than Minecraft's. Fix (built, untested): `SteveCamera.cpp` hooks after PlayerCamera::Update (SkyCraft's
call-site method) and, in third person while Steve is shown, puts the camera 4 blocks straight back from his eyes
(1.62 blocks up, 1.27 sneaking), no shoulder offset, pulled in by a ray against Skyrim's world (camera layer, 0.1
block margin), keeping Skyrim's look direction.
- Owner test 2: first person fine; third person broken (no Steve in view, the camera circled him when turning). Cause:
  the look direction was read from the camera root's X axis, which is not its facing (SkyCraft saw the same). Fix
  (built, untested): the direction comes from the render camera after pushing this frame's rotation down; a one-time
  log line checks the camera layout.
- Owner test 3: **5e-1 confirmed** (HUD, inventory, both camera views). Owner's new rule: controls follow the
  character, not the game (while Steve, Minecraft's keys). P as Minecraft's menu clashes with the owner's habits.
- Built (untested): controls follow the character (master design principle 20, DECIDED). Link version 8: Minecraft
  sends its key for each movement control and a map of every key it binds. Skyrim: every key Minecraft binds is
  Minecraft's (Esc is now Minecraft's pause menu, L advancements, F2, ...); Skyrim's keyboard controls are all off
  except the console, with Forward, Back, Strafe, Jump, Sneak, Sprint and Toggle POV moved onto Minecraft's keys
  (restored when Steve is hidden or a Skyrim menu opens); left click attacks, right click activates (Minecraft's
  "use"); the old G and P keys are gone. Minecraft's camera mode follows Skyrim's view (no crosshair in third
  person, as in Minecraft). Temporary "Skyrim menu (testing)" button top left of Minecraft's pause menu opens
  Skyrim's journal (save, load, quit in its System tab). Known gaps: Shift toggles sneak (Skyrim's rule) instead of
  holding; Minecraft's front view (third F5 press) is not supported; both until 5e-4. Screenshots: Win + Shift + S.
- Owner test 4: right click on doors works; A, S, D and Space did not (W did). The log showed the control map edited
  as intended, so editing Skyrim's control map is unreliable (SkyCraft never relied on it). Fix (built, untested;
  link version 9): the control map is left alone; each Minecraft movement key reaches Skyrim's controls labelled with
  the Skyrim control it stands for (ButtonEvent user event). Owner: sneak must follow Minecraft's own setting; with
  Minecraft's "Sneak: Hold" the release is passed to Skyrim as a second press, with "Toggle" each press toggles.
- Owner test 5: **movement, sneak and the HUD confirmed** ("looks amazing"). Two findings: (1) jumping while sprinting
  is impossible: that is Skyrim's own rule (vanilla Skyrim blocks jumps while sprinting); it goes away with 5e-4,
  when Minecraft's movement moves Steve, so no workaround now. (2) Holding right click should grab and carry objects
  like holding E in Skyrim. Fix (built, untested): right click now reaches Skyrim labelled as its own Activate control
  (press, hold to grab, release), replacing the one-shot activation.
- Owner test 6: holding right click grabs an object, but it **stays floating where it was** instead of following
  Steve's turning and staying in front of him (seen in third person; first person untested). Owner: fix later, move
  on. Suspects (UNVERIFIED): Skyrim's grab spring aims from the camera, which SteveCamera moves after Skyrim's camera
  update; or the held right-button events (labelled Activate) do not keep the grab updated. Check first person first.

**Next (owner: "we will move on"):** step 5e-4, Minecraft movement (Claude's recommendation; it also brings
  sprint-jumping). Read SkyCraft's CollisionField, PlayerPuppet, Collision.cpp and SkyCollision.java first.

**Next**
- Owner test of 5e-1 (both games through the RP2 shortcuts, Y in Skyrim): Minecraft's hotbar, hearts and hunger on
  Skyrim's screen; 1-9 and the wheel change the slot; E opens Minecraft's inventory with a working pointer; T chat
  types; P opens Minecraft's menu; G opens doors; Esc still opens Skyrim's menu. Then 5e-2 (combat).

### 2026-11-14 (night 4): steps 5b-1 and 5b-2, Steve in Skyrim (owner test 1: mostly good)

**Done**
- Owner delegated the method choice ("if our method is better use it or a combination"). Claude chose a combination
  (DECIDED by delegation; master design decision log): Steve in Skyrim by SkyCraft's geometry streaming, the Dragonborn
  in Minecraft by pose streaming (5a), our hub, bridge and travel unchanged.
- Minecraft mod: `client/avatar/` with SkyCraft's capture adapted (`AvatarExporter`, `SkyAtlas`, six accessor mixins;
  MIT notices kept, `third_party/skycraft.md`), our own `AvatarProto`, `AvatarLink` (shared memory
  `Local\ReadyPlayer2_Avatar_v1`, SkyCraft's ring layout) and `AvatarStream`, called every frame from
  `MinecraftAvatarMixin` (main loop, so it also runs in background mode). Compiles.
- Skyrim plugin 0.10: `AvatarLink.cpp` creates the shared memory, beats a heartbeat every frame, reads Steve's frames and
  textures, and logs a summary every 10 seconds (frames, vertices, Steve's size in blocks, textures). Builds.

**Broken or unknown**
- Untested. The block atlas (held items) is built but not sent yet. Minecraft in background mode runs at 10 fps, so
  Steve would update only 10 times a second until the cap is lifted while he is shown (as PoseTest does in Skyrim).
- Capturing in first person (SkyCraft only captures in third person) may leave parts out (UNVERIFIED).

**Next**
- 5b-2 (built after the owner said "keep going"; owner tests later): `adapters/skyrim/src/AvatarRender.cpp` hooks after
  Main::RenderWorld (SkyCraft's AE hook point, call bytes checked first), draws Steve's batches into Skyrim's main scene
  target with Skyrim's depth buffer, at the player's feet, turned to the player's heading (Minecraft now captures him
  facing +Z with his head turn kept). The Y test key switches between the Dragonborn's body (its meshes hidden, the
  skeleton keeps running) and Steve; third person only. Simple fixed lighting for now. Held items (block atlas) not drawn.
- Owner test 1 (November 14, late): **5b-1 passed** (logs read by Claude): Minecraft sent Steve about 120 times a
  second (30 when not in front), Skyrim received every frame intact, 432 vertices, 1.94 blocks tall, skin texture 64x64
  (the offline test account wears the default skin "Kai"). **Steve not drawn**: on the owner's Skyrim 1.6.1170 the
  RenderWorld call is not at SkyCraft's +0x85E (1.7.104). **Minecraft looked like a grey void** while streaming (cause
  unknown; the player was in the overworld; suspected: capturing during normal play).
  Fixes (built): the plugin now searches the frame function for the call; Minecraft captures only while Skyrim asks
  (link version 2, "wantAvatar" flag set by the Y key).
- Owner test 2 (November 15, 00:17): Minecraft grey again before Y (owner's screenshot: sky, nothing below); H and Y
  did nothing in Skyrim. Causes (Claude, from logs and saves): (1) the Minecraft player was saved inside
  `readyplayer2:limbo` by an earlier trip (the known "return spot only in memory" issue); not the Steve code. Fix
  (built): on joining, a player in limbo with no return spot goes to the world spawn. (2) Skyrim was not started by the
  RP2 3 shortcut: SKSE's log and the installed plugin are still from 23:22 last night, so the new plugin never loaded.
- Owner test 3 (November 15): **Steve appears in Skyrim** in place of the Dragonborn (5b-2 first look works), and
  walking in Minecraft animates him in Skyrim. Not yet: he glides without animation when Skyrim moves him, and does not
  turn. Fixes (built, untested; step 5c): Steve is placed and turned by the hidden body's own root node; Skyrim sends
  its horizontal speed and sneaking (link version 3), and while Skyrim is in front Minecraft runs its own walk rules
  from that speed (limb swing) and crouches when sneaking.
- Owner test 4 (November 15): **walking, running and turning work** ("it works"). Owner: the mouse turns the whole
  body at once, but in Minecraft the head turns first and the body follows only after a point. Fix (built, untested):
  Minecraft's own head and body rules (vanilla LivingEntity.tick and tickHeadTurn), run in `AvatarStream` from what
  Skyrim reports (camera heading and pitch, movement direction; link version 4): the head follows the camera (at most
  50 degrees off the body, pitch too); the body follows the movement (or faces away from it when walking backwards),
  closes 30% of the gap a tick, and is dragged when the head turns too far. Minecraft sends the body heading back and
  Skyrim turns Steve by it.
- Owner test 5 (November 15): **head and body turning confirmed** ("looks great").
- Built next (untested): held items, since Minecraft sends its block and item atlas once per Skyrim session (texture 0;
  textures now carry a version so Skyrim remakes changed ones); attack swing, since an attack starting in Skyrim calls
  Minecraft's own swing exactly as its attack key does (held item's attack animation). Ring now 64 MB (link version 5).
- Owner test 6 (November 15): **held items show and he swings**. Problems: quick attacks swing only once; items can only
  be switched in Minecraft; first person shows the Dragonborn; swimming not animated. Fixes (built, untested; link
  version 6): every swing Skyrim starts is counted (also inside a combo); keys 1-9 in Skyrim pick the Minecraft hotbar
  slot (Skyrim's favourites on those keys still fire); first person hides the Dragonborn's first-person meshes and
  draws Minecraft's own first-person arm and held item (captured from FirstPersonHandsAndItemsRenderer, Minecraft view
  space on Skyrim's camera axes, drawn over everything); swimming and moving in Skyrim uses Minecraft's swim pose.
- Owner test 7 (November 15): **all confirmed** (quick attacks, keys 1-9, first-person arm and item, swimming).

**Next**
- Owner (November 15): before moving on, Steve must feel exactly like Minecraft's Steve in Skyrim: his whole inventory
  and UI overlaid, Minecraft's attack pace, the Dragonborn's sounds muted, Steve behaving like Steve. Owner chose
  Minecraft's movement (principle 5 changed, decision log). Plan: step 5e in Tasks (5e-1 to 5e-5).
- Later 5b polish: Skyrim's lighting on Steve (sun, shadows, ambient, fog, point lights) by adapting SkyCraft's shader
  and frame constants (`WorldRender.cpp`); first-person hand field of view; Minecraft's 10 fps background cap while
  Steve is shown. Then 5d, the Dragonborn in Minecraft (pose streaming, ArmorStand research). Hard engineering.
  Claude reads both logs (Skyrim: ReadyPlayer2.log; Minecraft: adapters/minecraft/run/logs/latest.log).
- Then: fix what the test shows; Skyrim lighting from SkyCraft's shader; send the atlas (held items); lift Minecraft's
  10 fps background cap while Steve is shown.

### 2026-11-14 (night 3): step 5a, the pose-streaming go/no-go test: GO

**Done**
- Skyrim plugin 0.9 with `src/PoseTest.cpp` (temporary test key U). A 63-second run lifts
  the background frame cap, sends an action to the character's animation graph every 3 seconds (draw weapon, attack,
  power attack, walk, run, stop and sheathe, idle), reads every skeleton bone after each update, and logs once a
  second: updates per second, frames with a changed pose, hand and foot movement, bone count, read cost, and whether
  Skyrim was in the background.

**Results**
- Owner's test 2: **walking and running passed** (owner: legs moved, he really travelled across the cell). Log: walk
  moves him about 80 units a second with the left foot moving 50 to 130; run moves the foot about 250, also in the
  background; against the wall the run animation continues while he barely moves. Skeleton read: 48 nodes, 30 "NPC"
  bones (spine, arms, hands, head, legs, feet; no fingers or toes; to check before 5d).
- **Go/no-go: GO** for pose streaming in Skyrim (master design 4.4 item 1a, results recorded).
- Cost (owner ran `measure.cmd`): streaming at full rate in the background, Skyrim uses 7.6% CPU, 7.1% GPU (about
  normal play's CPU, half its GPU); with the 10 fps cap 1.3% CPU. The capped GPU reading (11.7%, before 2.3%) is odd;
  recheck. Likely saving: stop Skyrim drawing frames while it streams (PROPOSED). Test run is now 189 seconds.
- Owner's test 1 (log read by Claude): **core passed.** With Skyrim in the background and the cap lifted: 61 updates per
  second, the pose changed every frame, attacks moved the hand as much as in front (about 340 units a second), every
  graph event was accepted, and reading the pose cost 4 to 6 microseconds a frame. **Walking failed** in front and
  behind: setting the graph's "Speed" from outside does nothing (Skyrim recomputes it). Only 30 "NPC" bones were read
  (to check). Test 2 (built): walk and run use Skyrim's own auto-move, then he is put back on his start spot; the log
  also lists the bone names and how far he moved.

**Next**
- Research note written, then revised at the owner's request (AI video re-styling set aside; AI-built game mashups
  researched instead). Key find: **SkyCraft** (github.com/chasmlol/SkyCraft, MIT, Skyrim 1.7.104 + Minecraft 26.3,
  like ours) already draws Minecraft's posed Steve and blocks inside Skyrim's render pass with Skyrim's lighting.
  New proposal: Steve in Skyrim by reusing its geometry streaming; its shared-memory link for per-frame data.
  `docs/research/avatar-rendering.md`; recommendations PROPOSED, waiting for the owner. Next: 5b, Steve in Skyrim:
  study SkyCraft's link, AvatarExporter and WorldRender, then adapt them. Hard engineering.
- Optional: pin him in place while walking.

### 2026-11-14 (late night, continued): step 5 plan

**Done**
- Owner postponed 4b and 4c; step 5 (avatar rendering) is next (master design section 12, decision log).
- Claude proposed a step 5 plan (below, PROPOSED). Route (b), sampling, first: it is required anyway for other
  players' avatars (principle 18). Compositing (route a, O21) is measured later as an option for your own avatar.

- Owner's requirement (DECIDED): avatars move exactly as in their home game, all animations working. From the
  owner's claude.ai discussion, the method changed to **pose streaming** (PROPOSED; master design 4.4, item 1a):
  the home game animates the parked character and streams its skeleton pose; the visited world draws the sampled
  body. No animation files are converted. Compositing becomes optional. Steve still goes first.
- Claude's review: a sound plan, better than converting animations. Concerns recorded as UNVERIFIED in 4.4 item 1a:
  Skyrim's walk may need the parked character to actually move; the home game must run at full rate while the avatar
  is shown (cost to measure); one or two frames of delay; foot sliding. Correction to the discussion: Skyrim Together
  (UNVERIFIED) syncs animation actions, not bone poses; full poses are still right here, because viewers do not run
  the avatar's home game.

**Step 5 plan (PROPOSED)**
- 5a. Research (Claude) plus the go/no-go test in Skyrim, since it decides the whole method: a test key makes the
  parked character in the holding cell play its animations while Skyrim draws nothing, and the plugin logs his bone
  positions each frame. Also research: drawing a skinned model in Minecraft, and showing an externally posed body in
  Skyrim. Result: `docs/research/avatar-rendering.md`.
- 5b. Steve in Skyrim, first look: the Minecraft mod reads Steve's model shapes and skin from the running game; the
  importer builds a Skyrim model; Skyrim shows it as the player's body in third person, posed by background Minecraft.
- 5c. Steve moves like Steve (limb swing streamed from Minecraft, speed matched to movement).
- 5d. Dragonborn in Minecraft: his body (read from the running Skyrim or sampled) drawn in Minecraft, posed by
  background Skyrim.

**Next**
- 5a. Hard engineering: stay on the strongest model.

### 2026-11-14 (late night): portal loop, step 4a (trips)

**Done**
- Bridge protocol 0.2 (PROPOSED): `hello` carries the game's process id; new `portal` (game to hub) and
  `trip` (hub to game, `leg` arrive or depart) messages. `protocol/bridge.md` "Trips".
- Hub 0.2: runs one trip at a time (destination arrives first, the other game departs), then brings the
  destination window to the front (the other stays behind) (`GameWindows.cs`). Typed test: `portal <from> <to>`.
  Claude checked the messages with two fake games; the window swap could not be checked without the real games.
- Minecraft mod 0.3: `trip` turns background mode on or off; `/bridge portal skyrim`; grants Windows' foreground
  permission (JNA) before a portal; closes a pause menu when background mode changes. Fixed: `/rp2 background off`
  when not in background mode used to teleport the player to spawn.
- Skyrim plugin 0.8: `trip` uses the holding cell; O key = trip to Minecraft. Copied into the test copy.

**Owner's test (4a)**
1. Start RP2 1 - Hub, RP2 2 - Minecraft test (enter a world), RP2 3 - Skyrim test (load a save).
2. In Skyrim, press O. Expected: Skyrim's character goes to the holding cell, Minecraft comes to the front, Skyrim
   stays behind it.
3. In Minecraft chat type `/bridge portal skyrim`. Expected: Minecraft goes to background mode (may show the known
   30-second loading screen), Skyrim comes to the front with the character back where they stood.
4. Repeat 2 and 3 a few times. Report what happened, and send `%LOCALAPPDATA%\ReadyPlayer2\hub.log` if a window
   did not come to the front.

**Owner tested 4a: every trip worked** (both directions, repeated). One bug: back in Skyrim, the Windows
mouse pointer showed over the game and drifted while turning (Minecraft was fine). A first fix in the plugin
(force-hide and confine the pointer) was dropped as a symptom patch at the owner's prompting; the plugin is back
to how it was. Likely cause: the hub minimized Skyrim and restored it, a path borderless Skyrim handles badly.
The hub now leaves the other game behind instead of minimizing it (same as an Alt-Tab). **Owner retested:
fixed, everything works.** Cause confirmed: restoring minimized Skyrim. The Skyrim start script now installs
the newest plugin first (Skyrim locks the file while running).

**Broken or unconfirmed**
- Whether a game left behind costs the same as a minimized one is UNVERIFIED (measure with `scripts/measure.cmd`).
- Minecraft's background return spot is kept only in memory: quitting Minecraft while in background mode loses it.
- Skyrim's character starts at home: the first trip should begin in Skyrim (O), or Minecraft's arrival does nothing.

**Next**
- 4b, portals you walk into.

### 2026-11-14 (night): the bridge

**Done**
- Bridge protocol 0.1 (PROPOSED): `protocol/bridge.md` and `bridge.schema.json`. JSON over a local WebSocket
  at `ws://127.0.0.1:47682/bridge`; messages hello, welcome, peer, notice, travel, travel_state, background, error.
- Hub 0.1 (`hub/ReadyPlayer2.Hub`, .NET 10, ASP.NET Core): passes messages between games; typed test commands
  (`help`); log in `%LOCALAPPDATA%\ReadyPlayer2\hub.log`. Claude checked it with two fake games: hello, routing,
  broadcast, disconnect notices, and the "not connected" error all work.
- Minecraft mod 0.2: `BridgeClient` (Java's built-in WebSocket) and the `/bridge` client commands; `background`
  messages run `/rp2 background on|off`. Builds.
- Skyrim plugin 0.7: `Bridge.cpp` (IXWebSocket 12.1.0 from vcpkg, no TLS); notices in the top-left corner;
  `travel` runs the safe-home trip; every trip, also by H, is reported. Builds; copied into the test copy.

- Owner tested in both games: connection status, `say`, `travel away` and `back` from Minecraft, and H in
  Skyrim reported to Minecraft chat. All worked. Desktop shortcuts added (`scripts/make-desktop-shortcuts.ps1`).

**Broken or unconfirmed**
- The JSON-instead-of-Protobuf choice is still PROPOSED (owner has not confirmed). IXWebSocket's license notice must ship with the plugin once it is
  distributed. Whether another program uses port 47682 is not checked (UNVERIFIED).

**Next**
- Owner tests the bridge; then step 4, the portal loop.

### 2026-11-14 (evening): Steve-block test

**Done**
- Importer generates `ReadyPlayer2.esl` with Static RP2_MC_Stone and a cube mesh (sampled Minecraft
  stone texture, box collision, BSX flag 2) into the test copy. Plugin 0.5: K places against the face
  in view (grid raycast), L removes. Owner confirmed: looks right, collision works, stacks on every
  face, survives save and load. Start the test copy with `scripts/start-skyrim-test.cmd`; screenshots
  land in `C:\Games\Skyrim RP2\ScreenShot#.png`.

**Broken or unconfirmed**
- NPC reactions to blocks not tested. Building does not feel like Minecraft yet (expected: no Steve
  input, hotbar, outline, sounds, or avatar).
- Git author is still the placeholder "Ready Player-2" (commits use `git -c user.name=... -c user.email=...`).

**Next**
- Step 2: safe home.

### 2026-11-14 (evening, continued): safe home

**Done**
- Owner: no time freeze, because the game is online; recorded in master design 4.11 and the decision log.
- Importer generates the holding cell RP2_HoldingCell (0x900) into `ReadyPlayer2.esl`: dark interior,
  5 by 5 stone floor, walls three high, arrival marker (COCMarkerHeading base, checked against Skyrim.esm).
- Plugin 0.6 (`Travel.cpp`): H sends the character away and back; return marker and "away" state in
  the SKSE co-save. Owner confirmed: leave, return, save and load in the room, and leave again all work.
- Fixed from the owner's tests: J opened the journal (now H); falling off the floor (walls); blocks
  invisible outdoors (object bounds, BSFadeNode root, redraw on place); after a load, the arrival
  marker is not in memory (center on the cell, then place on the arrival spot).

**Broken or unconfirmed**
- Followers and horses not tested. The character's needs and effects still run down while away.

**Next**
- Step 3: the bridge.

### 2026-11-14

**Done**
- Phase 1b, step 1 measurements: Minecraft behind Skyrim uses 1.4% CPU and 1.6% GPU when unfocused,
  and 0.4% CPU and 0.2% GPU in background mode; 2.3 GB RAM either way. Skyrim unchanged. Entering and
  leaving background mode worked; leaving was instant.
- The test client's `pauseOnLostFocus` set to false in `adapters/minecraft/run/options.txt` (F3+P did
  not work on the owner's keyboard).
- Recorded the owner's frame-rate requirement and the PROPOSED rule: cap only while nothing from the
  background game is on screen (master design 4.11).

- With the owner's OK, backed up `Documents\My Games\Skyrim Special Edition\SkyrimPrefs.ini` to
  `SkyrimPrefs.ini.rp2-backup-2026-11-14` and added `bAlwaysActive=1` under `[General]`. **To undo:**
  delete SkyrimPrefs.ini and rename the backup back. That line had no effect; the working copy is in
  `Skyrim.ini` (backup `Skyrim.ini.rp2-backup-2026-11-14`, undo the same way). Until undone, Skyrim
  keeps running when unfocused.
- Phase 1b, step 2 measured: Skyrim behind Minecraft keeps running; hidden it costs 8.2% CPU and
  13.5% GPU, minimized 8.2% CPU and 1.4% GPU, 1.8 GB RAM either way. Sound keeps playing.

- Built the Skyrim adapter's first plugin (`adapters/skyrim`, CommonLibSSE-NG 16.5.0 as a submodule,
  Visual Studio 2022 Build Tools, vcpkg in `Tools/vcpkg`): it logs that it loaded and whether Skyrim is
  in front or in the background. Checked: CommonLibSSE-NG supports 1.7.104 and is GPL-3.0-or-later;
  SKSE 2.3.1 supports 1.7.104 (only on Nexus). Decided: copy plugins straight into the game's
  `Data\SKSE\Plugins` and list every added file, rather than using Mod Organizer 2.

- Skyrim 1.6.1170 test copy set up at `C:\Games\Skyrim RP2` (Steam depots; Steam install still
  1.7.104), with SKSE 2.2.6, Address Library 13 (1.6.1170 files), and `ReadyPlayer2.dll`; every added
  file is in `docs/skyrim-installed-files.md`. **The plugin loads in 1.6.1170** and logs the game data
  loading and Skyrim moving to the background. Start it with `C:\Games\Skyrim RP2\skse64_loader.exe`.
- 1.6.1170 quit silently at startup until `%LOCALAPPDATA%\Skyrim Special Edition\ContentCatalog.txt`
  (written by 1.7) was moved aside (renamed `ContentCatalog.txt.moved-for-1.6.1170-test`; the original
  is also backed up as `ContentCatalog.txt.rp2-backup-2026-11-14`). The file is shared with the Steam
  1.7.104 install, which should rebuild its own; if 1.7 play has Creation Club problems, restore the
  backup. Switching between the two versions will need this file swapped each time (the hub's job later).

- Owner tested the 1.6.1170 copy: Lightsong's save loads, the game plays normally, and keeps running
  when tabbed out; the plugin logged every switch between front and background. Step 3a passed.

- Phase 1b, step 3b: plugin 0.2 refused sounds and lost music (owner caught it); plugin 0.3 pauses
  Skyrim's XAudio2 engine instead, and the owner confirmed sounds and music pause and resume
  cleanly. Measured Skyrim in background mode behind Minecraft: 1.5% CPU, 2.3% GPU, 1.9 GB RAM.
  Phase 1b finished.

**Broken or unconfirmed**
- Entering background mode shows "Loading terrain" for 30 seconds (Minecraft waits to draw the new
  area). To fix later.
- Background mode does not reduce Minecraft's RAM (2.3 GB).

**Next**
- Phase 1b, step 2: Skyrim behind Minecraft without a plugin.

### 2026-11-14 (session continued from 2026-11-13, ended near midnight)

**Done**
- Phase 1 finished and tagged `prototype-1` (owner confirmed the spoken voice and line of sight).
- Phase 1b, step 1 built: Minecraft background mode (`/rp2 background on|off`) and
  `scripts/measure.cmd`.
- First measurement, "Skyrim alone", standing still in Dragonsreach: CPU 8.1% average (of 16 logical
  cores), RAM 2.1 GB, GPU 14% average, graphics memory 3.7 GB. The first attempt (23:54) is not valid:
  the owner moved and tabbed out, and Skyrim pauses when unfocused. Use the 23:58 row.

**Broken or unconfirmed**
- Background mode has not been tried in a world yet (the limbo dimension, hidden world, blocked sound,
  and the return trip).
- The script gets about 15 samples a minute instead of 30, because Windows' GPU counters are slow to
  read. Enough for averages.

**Next**
- Measurement steps 2 to 4 (see "Current phase and next step"), then record the results in master
  design section 12 and move to Phase 1b, step 2 (Skyrim behind Minecraft without a plugin).

### 2026-11-13

**Done**
- Read CLAUDE.md and MASTER_DESIGN.md. Downloaded a portable JDK 25 into `Tools/` (checksum verified).
- Built prototype 1: Fabric mod for Minecraft 26.3 with a JSON-defined "Force Shout" (Z key or
  `/rp2 shout`), resolved on the server. The test client launches and loads the mod without errors.
- Recorded decisions in MASTER_DESIGN.md: it is now the source of truth; non-commercial (principle
  13); sampling (4.10); sampled avatar models allowed (4.4); sample first (principle 14).
- Organized the repository into the long-term folder layout, with a README in each folder, a
  stricter `.gitignore` (cache and game file types), and this progress log. Moved the shout's ability
  file to `content/abilities/`.
- Located the game installs for sampling (read-only) and saved them in
  `importer/game-paths.local.json` (ignored by Git; `game-paths.example.json` shows the format).
  - Skyrim SE 1.7.104 at the Steam default path, with Anniversary Edition content. Data archives
    total about 17 GB: sounds in `Skyrim - Sounds.bsa`, shout and effect records in `Skyrim.esm`.
  - Minecraft launcher folder `%APPDATA%\.minecraft`. Only 26.2 is downloaded there (asset index 32);
    the mod targets 26.3 (asset index 34), which the launcher fetches the next time it runs the
    latest release. Sounds are in `assets/objects` (named through `assets/indexes`); textures,
    models, and data are inside each version's jar.

- Owner playtested the shout: it works (step 1a).
- Researched sampling tools and confirmed locally, read-only: the shout's sounds are `.wav` in
  `Skyrim - Sounds.bsa`; `Skyrim.esm` links shout → words → spells → effects → sounds; FFmpeg on
  this PC decodes xWMA and encodes Ogg. Report in `docs/research/sampling-tools.md`.

- Installed the .NET 10 SDK (winget). Built `importer/` (Mutagen 0.54.4 and FFmpeg): it samples
  119 shouts and 71 sound events into `cache/` in about 8 seconds. Reworked the mod: multi-word
  shouts charged by holding Z, a generic Skyrim shout translator with condition support, a
  translation table in `content/translation/skyrim.json`, and a client mixin that loads the cache's
  sound pack. Verified in the test client log: the sampled shout loads with 3 words, the pack is
  active, and no sound files are missing.

- Recorded in MASTER_DESIGN.md: new death rule (principle 7, superseding the old one), prototype 5
  "home-world authority with background mode" (4.11, roadmap), translation as the base layer with
  home authority as an optional upgrade, and the damage and death translation (4.12).

- Wrote `protocol/ability.md` (ability format 0.1) and `protocol/ability.schema.json`. Switched the
  adapter, `content/abilities/force_shout.json`, and `content/translation/skyrim.json` to the
  protocol's neutral units (meters, share of health, meters per second). Checked: the mod builds,
  the schema is valid, the placeholder file passes it, and the converted numbers equal the old
  ones exactly, so the shout behaves the same.

- Evaluated Universal Moder from its repository files (`docs/research/universal-modder.md`):
  recommend installing it for in-game testing, the Bethesda playbook, and showcase videos; its
  compositing technique added to prototype 5. Recorded the quality bar (principle 15) and the
  avatar appearance rule (4.4).

- Verified and saved the tools survey (`docs/research/tools-survey.md`), with corrections: we are
  on Minecraft 26.3, which has native transfers; CustomMCglTF is 1.20.1 only (moved to WATCH);
  Address Library supports 1.7.104; CommonLibSSE-NG lacks 1.7 (the GG fork has it). Recorded
  planned dependencies (master design 11.3) and the decision to stay on 26.3. Studied
  Archipelago's protocol and proposed our item ID, data package, and ledger design
  (`docs/research/archipelago-protocol.md`, master design 4.9.9).

- Owner decided: Universal Moder is not installed (read on GitHub when needed); the effect
  player and demo video move to after prototype 5.

- Evaluated existing shout mods (not reused). Built importer 1.1: the spoken shout voice for all
  10 player voices (64 shouts have voice lines; 1,297 sound events, about 28 MB of cache). The mod
  plays "FUS..." while charging and the ending on release; `/rp2 shout N` now behaves like holding
  the key. Ability format 0.2 adds `voice`. Verified: builds, schema passes, the test client loads
  the voice lines with no missing sounds.

- Owner confirmed the spoken voice works, and that the male even-toned voice is right. Recorded
  principle 16: every player owns every game used in their session, with no fallbacks. The mod no
  longer falls back to a placeholder shout; without sampled data the shout is unavailable with a
  message. The placeholder moved to `protocol/examples/`. Builds; the missing-data message has not
  been tried in game.

- Importer reads the player's character from the newest Skyrim save header (Lightsong, male Nord),
  and picks the voice from the race's default voices in the game data; the mod uses it. Shouts now
  need line of sight. Recorded principle 17 (home game always in background, pending Phase 1b,
  with a written fallback decision) and moved prototype 5's core tests up to Phase 1b.

- Recorded the scaling decisions: two-game cap (principle 18), only fully moddable games with a
  criteria checklist (principle 19, 11.4), common formats as hubs and items by traits (4.13).
  Consequence: sampling avatar models and animations is now required (scheduled with prototype 5).
  GitHub left alone for now (owner).

- Owner confirmed line of sight. Phase 1 finished: tidy-up review (setup guide, README, importer,
  content, and third_party READMEs updated to match what was built), tagged `prototype-1`.

- Phase 1b, step 1 built: Minecraft background mode (no world rendering, sounds blocked at the
  source, 10 fps cap, keeps running unfocused, player parked in an empty `limbo` dimension) and a
  measurement script. Verified: builds, both mixins load, the script finds the game and records
  it. Not yet tried in a world: the limbo dimension and the background command.

**Broken or unconfirmed**
- Owner playtested the sampled shout: it works as expected (task 2a).
- Owner's PC (read locally): 61.6 GB RAM, AMD Ryzen 7 9800X3D (8 cores, 16 threads),
  NVIDIA GeForce RTX 5070 Ti. Relevant to a possible two-games-at-once test.
- The shout's visuals are still placeholders under principle 14; its sounds, numbers, and name are
  now sampled.
- Commits use a placeholder author name ("Ready Player-2").

**Next**
- Owner playtests the sampled shout (task 2a); then tune, and start version 1.1 (spoken voice).
