# Developer notes (for Claude Code)

Read this before building anything. It holds how to build and check each part on this PC, and every pitfall found so
far, so that no session repeats a mistake or undoes a fix. `PROGRESS.md` says what was done and what is next; the master
design says what was decided. Add to this file whenever something non-obvious is learned (same commit as the fix).

## This PC

- Shells: PowerShell (default) and Git Bash. **No Python, no Node.js.** Edit files with the editor tools; for scripted
  edits use sed or awk in Bash, or PowerShell (`ConvertFrom-Json` reads JSON).
- Java: the portable JDK in `Tools\jdk-25.0.5+8` (set `JAVA_HOME` to it for Gradle). .NET 10 SDK is installed. Visual
  Studio 2022 Build Tools and vcpkg (`Tools\vcpkg`) for the Skyrim plugin.
- Games: Skyrim SE (Steam, read only) at the path in `importer/game-paths.local.json`; the Skyrim test copy
  `C:\Games\Skyrim RP2` (1.6.1170, what the plugin runs in); Minecraft launcher install in `%APPDATA%\.minecraft` (has the
  26.2 game file); the mod itself runs Minecraft 26.3 from Loom's cache in the test client.
- Other Java processes are always running (VS Code's language servers, the Gradle daemon). Never stop Java processes
  by name; the Minecraft test client is the one whose command line contains `KnotClient`.

## Git

- Commit with the project identity (no global identity is set):
  `git -c user.name="Ready Player-2" -c user.email="noreply@example.invalid" commit -m "..."`, ending the message with the
  Co-Authored-By line. Small commits, one step each.
- GitHub: the owner allowed publishing on November 18, 2026, to the account Llghts0ng (`origin`). Push only commits the
  owner has asked to share; contributors push their own branches, the owner merges into `main`.
- `Ideas written by human.txt` at the root is the owner's own note: never commit or delete it.

## Building and checking each part

| Part | Build | Check without the owner |
| --- | --- | --- |
| Launcher and hub (C#) | `cd hub\ReadyPlayer2.Hub; dotnet build -c Release` (or `scripts\start-launcher.cmd`, which builds and opens it) | `scripts\launcher-screenshot.ps1 <out.png> [-Show settings or play] [-Hello]`, then look at the picture; `-Hello` also checks the bridge (a fake Minecraft adapter must show as connected) |
| Player package (L6a) | `scripts\build-package.ps1` (about 3 minutes; `-NoInstaller` only gathers `Tools\package\app`) | Install into the scratchpad, never over the owner's shortcuts: `ReadyPlayer2-Setup-<v>.exe /VERYSILENT /SUPPRESSMSGBOXES /TASKS="" /DIR="<scratch>\rp2-install-test"`; run it as `ReadyPlayer2.exe --instance 2 ...` and read `%LOCALAPPDATA%\ReadyPlayer2\instance-2\hub.log` (first lines say "installed package"); uninstall with `unins000.exe /VERYSILENT` |
| Importer (C#) | `cd importer\ReadyPlayer2.Importer; dotnet build -c Release` | `dotnet run -c Release --no-build -- --only body` (Dragonborn), `--only steve`, or `--only blocks` (our plugin: blocks, cells, terrain boxes); without `--only` it samples shouts too (slow). `run-importer.cmd` passes its arguments on |
| Avatar files (.glb) | made by the importer into `cache\` | `scripts\gltf-check.cmd <file.glb> <out.png> [bone degrees]...`: validates, lists bones and size, draws front and side views; bend bones to check pivots and weights. Then look at the picture |
| Minecraft mod | `cd adapters\minecraft`, `JAVA_HOME` set, `.\gradlew build` | Startup check: `.\gradlew runClient` in the background, wait for "Sound engine started" in `run\logs\latest.log`, search it for mixin errors, then stop only the `KnotClient` process. Mixins are `defaultRequire 1`, so a wrong target crashes at load |
| Skyrim plugin | from PowerShell: `cmd /c C:\ReadyPlayer2\adapters\skyrim\build.cmd` (from Bash `cmd //c build.cmd` does not find it) | Builds only; running it needs the owner. Raise `VERSION` in `CMakeLists.txt` with each change so logs show which build ran. The RP2 3 shortcut installs the newest build |
| Avatar link (shared memory) | `AvatarProto.java` and `AvatarLink.cpp` mirror each other | Change both together and raise `VERSION` in both (29 since 6d-3: events 3 `kEvDragonHurt` and 4 `kEvDragonRespawned` in the Minecraft-to-Skyrim event ring, which SteveCombat drains and passes on to McMobs, input kind 11 `kDragonDied`, visit flag 128 `kDragonDead` (Minecraft's player does not follow him); 28 since 6d-2 polish: message kind 10 `kDragonUse`, his Activate as Minecraft's Use, and mob flag 2 for villagers, who get a person stand-in, every other mob a wolf; 27 since 6d-2: message kind 9 `kDragonHit` in the Skyrim-to-Minecraft input ring, which Minecraft now drains during a Dragonborn visit too, passing on only those; 26 since 6d-1: the mob table at the end, `OFF_MOBS`, 96-byte records; 25 since 6c-2: mouse buttons and wheel at +96 and +100 in the drive, `kDragonMenu` 64 in the visit flags; 24 since 6c-1: the Skyrim-to-Minecraft interface picture, a triple buffer at the end, `OFF_SKY_UI_CTL`; 23 since camera parity: the visit carries Skyrim's camera position, its slot 0x200 with the drive at +0x100; 22 since 5d-6a: Skyrim's pose carries its live appearance file at the same place as Steve's; 21 since 5d-8b: water boxes after each terrain section's boxes; 20 since 5d-7c: message kind 23 drops a terrain section, and sections are resent while he is there; 19 since 5d-7b2: Minecraft's keys and mouse for the Dragonborn at +0x80 in that slot; 18 since step 5d-7b: the Dragonborn visit slot at the end, Skyrim to Minecraft; 17 added the terrain request and message kinds 20 to 22; 16 retired message kind 5); Minecraft refuses a different version and logs it |

**Reading Minecraft's code:** unzip Loom's sources jar
(`adapters\minecraft\.gradle\loom-cache\minecraftMaven\net\minecraft\minecraft-clientOnly-*\26.3\*-sources.jar`) into the
scratchpad and grep it. Minecraft 26.x is not obfuscated: class and method names are the real ones. For a library's API,
`Tools\jdk...\bin\javap -cp <jar> <class>`. For a .NET library's API, a small reflection probe in the scratchpad.

**Editor diagnostics:** VS Code reports Java errors before Gradle has refreshed (for example after adding a dependency or
import). Trust `gradlew build`.

## Shared avatar method (protocol/avatar-link.md)

Axes and units everywhere: glTF's, Y up, front +Z, 1 metre = 1 block = 70 Skyrim units.
- Skyrim to glTF: (x, y, z) -> (-x, z, y) / 70 (a proper rotation, no shift).
- Minecraft model space to glTF: (x, y, z) pixels -> (x / 16, 1.501 - y / 16, -z / 16), then the renderer's resize
  around the feet (player: 0.9375, read from `AvatarRenderer.scale` by the model tool).

## Pitfalls found (do not reintroduce)

1. **NIF rotations (NiflySharp `Matrix33`):** for System.Numerics row-vector matrices, row 1 is (M11, M12, M13). The
   other order looked plausible and was wrong; found by the importer's bind self-check (must print 0).
2. **Skyrim skinning:** a vertex goes to bone space with the bone's `SkinTransform` alone; NiSkinData's overall skin
   transform only says where the bind pose was. Body parts are bound with the skeleton at rest; hair, eyes and mouth with
   the head at the origin. glTF allows one bind matrix per bone, so each mesh is moved into the skeleton's rest pose first
   (`BodySampler.cs`). The self-check per mesh must print 0.
3. **Shifted conversions:** when a conversion has a shift (Minecraft's 1.501), bones must be built as
   `LinearPartInverse * partWorld * ToGltf`, not `Inverse(ToGltf) * partWorld * ToGltf`. The second cancels the shift and
   puts every pivot at the feet; the rest pose still looks right, so only bending bones shows it (`gltf-check` with bones).
4. **Minecraft 26.3 drawing:** entity render types draw quads; send each triangle as a quad with its last corner
   repeated. `PoseStack` turns with `rotateDegrees(Axis, degrees)`.
5. **ModelDump (Minecraft's models from the install):** call `Bootstrap.bootStrap()` first (some models read the
   registries); untextured models give 0/0 texture coordinates (written as 0); run it with the cache folder as working
   folder, since Minecraft's logger creates a `logs\` folder where it runs.
6. **Side-by-side tests:** Minecraft pauses (and blurs behind the pause menu) when its window is not in front in single
   player. Since November 18 the mod skips that pause whenever Skyrim is connected (`PauseWhileAwayMixin`); never ask the
   owner for F3+P or other F-key combinations (they do not work on the owner's keyboard).
7. **Skyrim in the background** runs at 10 frames a second unless something asks for full rate (`WantsFullRate` in
   `plugin.cpp`); anything streaming from Skyrim must ask.

8. **Minecraft versions differ in small APIs:** the launcher install here is 26.2, the mod is built for 26.3. Code that
   runs against the player's install (the model tool, offline checks) must only use calls present in both, for example
   26.2's `PoseStack.mulPose(Axis.YP.rotationDegrees(...))` against 26.3's `rotateDegrees(Axis, ...)`.
9. **Build output in PowerShell:** do not cut the Skyrim build output with `Select-Object -First N` (the result line
   comes last); filter for `error|Built|FAILED` instead. A first build after adding a vcpkg port downloads it first.
10. **Mixin and accessor names** go in `src/client/resources/readyplayer2.client.mixins.json` (client) and must be added
    there, or they silently do nothing; a startup check proves they apply.

11. **Skyrim without its plugin:** if Steam is not running and signed in when the test copy starts, Skyrim starts Steam,
    Steam restarts Skyrim, and that Skyrim runs without SKSE or our plugin: no test key works, `ReadyPlayer2.log` is not
    rewritten, `skse64.log` is empty, and Steam's start time equals the loader's (owner's test, November 16, 2026).
    `scripts\start-skyrim-test.cmd` (the RP2 3 shortcut) now starts Steam and waits for sign-in first. When the owner
    reports "nothing happens" in Skyrim, check the date of `ReadyPlayer2.log` before suspecting the code.
12. **Backslashes in sed and awk:** they turn backslash-f, backslash-t, backslash-s and similar inside replacement text
    into control characters or drop the backslash (it broke Windows paths four times on November 16). Edit lines that
    contain backslashes with the editor tool, never with sed or awk, and look at the result.
13. **Keys while Steve is shown:** Skyrim gives every key Minecraft has bound to Minecraft, and Minecraft 26.3 lists its
    F3 debug shortcuts as bindings (F3+N, F3+H, F3+L... appear as N, H, L in `run\options.txt`). Our Skyrim test keys are
    therefore reserved in `SteveControls.cpp` (`IsTestKey`); add every new Skyrim test key there and to
    `docs/test-keys.md`.
14. **Y alone is not a trip:** with Y but no trip, Skyrim still moves Steve (Skyrim's movement, combat and swimming).
    Minecraft's movement and combat (5e-2, 5e-4) only run on a trip (`/bridge portal skyrim` with the hub running). Test
    instructions about how Steve moves or fights must start a trip (owner's test, November 16: "feels like Skyrim again").
15. **Skyrim's live skeleton is smaller than the importer's:** the test copy's live skeleton has 50 nodes and no finger
    or toe bones; the importer read the Steam install's modded 99-node `skeleton.nif`. The importer must read the install
    the game runs. Drawers must make missing joints follow their parents (spec section 6).
16. **Client game test (Minecraft 26.3):** hide the HUD with `client.gui.hud.toggle()` (there is no
    `options.hideGui` any more); screenshots are saved as `NNNN_<name>.png` in
    `adapters\minecraft\build\run\clientGameTest\screenshots`, and the run folder is deleted at the start of each run.
    Tests may drive the avatar drawer through the `test*` hooks in `DragonbornMode`.

17. **Minecraft 26.3's graphics classes** are in `com.mojang.renderpearl.api` (`GpuTexture`, `GpuFormat`, buffers,
    command encoders), not `com.mojang.blaze3d.textures`. Some textures exist only on the graphics card (the paletted
    armour-trim atlas `minecraft:paletted/atlas_N`): `AvatarExporter.readTexture` cannot read them; copy them back as
    Minecraft's `TextureUtil.writeAsPNG` does (`SteveExporter.gpuImage`; the result arrives a frame or two later).
18. **Armour for the player is drawn with `PlayerModel` instances too** (not only the body): the live exporter treats
    the first `PlayerModel` submitted as the body, which holds because the body is drawn before its layers.
20. **The body capture in `AvatarExporter` must stay** even though its triangles are no longer sent (5d-5c): it is what
    feeds `StevePoseSender` and `SteveExporter` (pose and live appearance file). `AVATAR` is capture-only (`lookOnly`);
    `HAND` still streams triangles and textures, and needs the block and item atlas (`REN_ATLAS`).
21. **Planes are not ground (5d-0); use real collision objects:** planes added in Havok's `ProcessConstraintsCallback`
    stop a character, but Skyrim still says "in the air": Havok's own support answer was already "supported", and setting
    `kSupport` and the surface info after `CheckSupportImpl` (vtable 0x0D, which does run every frame) is undone later in
    Skyrim's update (owner's tests 0.21 and 0.22, November 18). Real objects with their own collision (placed statics with
    a box in the NIF) work at once (0.23: 224 blocks placed in 0.8 ms, loaded in 44 ms). Owner chose real objects (option
    A); the planes code was removed in 0.24 (in git history before that).
22. **Terrain boxes (5d-7a):** Skyrim objects scale only evenly, so the importer makes 729 box statics (every
    power-of-two size from 1/16 to 16 blocks per side, local IDs 0xA00 + (x * 9 + y) * 9 + z, sizes along Skyrim's x, y,
    z, so y is Minecraft's z). Keep that order in `TerrainSpace.cs` and `McBlockCollision.cpp` together. Rebuild them
    with `run-importer.cmd --only blocks` (a few seconds; skips shouts). NiflySharp's lighting shader already wraps
    textures (`_textureClampMode` defaults to WRAP_S_WRAP_T; there is no public setter on `BSLightingShaderProperty`).
23. **Skyrim movement settings (5d-7a follow-up):** SkyrimSE.exe has `fJumpHeightMin` (jump height in units, default 76)
    but no step-height or walkable-slope setting (searched its strings: only `fMaxStepVertError`, `fSmoothingStepHeight`
    and `fCharacterControllerMultipleStepSpeed`, none a step-up height). Skyrim's own stairs climb by ramps in their
    collision; ours use a step assist in `McBlockCollision.cpp`. Restore every changed game setting when leaving.
24. **The player's physics shapes (5d-7a doorways):** `bhkCharacterController::shapes` holds two lists: [capsule 0.51 x
    1.83, capsule 0.57 x 1.66] and [convex hull 0.61 x 1.93 (18 vertices), capsule] (Havok units, about a block). The
    hull is what did not fit a 2-block hole; trimming only the capsules changed nothing (0.29). `McBlockCollision.cpp`
    scales the hull (vertices, face planes, box) about its bottom and restores it on leaving.
25. **Input into Skyrim from outside (5d-7b2):** played in through `BSInputEventQueue` right after the keyboard's and the
    mouse's own `Poll` (vfunc 2 of `VTABLE_BSWin32KeyboardDevice` / `MouseDevice`), so every handler sees it as real
    input. A key needs a press (value 1, held 0), a held event every frame (value 1, held seconds), and a release (value
    0, held > 0); the queue takes 10 button events and 1 mouse event a frame (add to the existing mouse event). Key
    tables for both directions are in `KeyCodes.h`. Skyrim's input sinks run even in the background (5d-7b log).
26. **Minecraft client chunks (5d-7c):** `ClientLevel.hasChunk` always returns true (a missing chunk reads as air). Ask
    `level.getChunkSource().getChunk(x, z, ChunkStatus.FULL, false) != null`. Block changes on the client all pass
    through `ClientLevel.sendBlockUpdated`, and whole chunks through `onChunkLoaded` (`TerrainChangeMixin`); building one
    section's boxes takes about 0.5 ms, so never rescan sections on a timer.
27. **Placing objects while the player moves (5d-7c):** with `PlaceObjectAtMe` then `SetPosition`, the owner's 0.33 test
    saw stray boxes that are not in Minecraft and got stuck in the ground (suspected: the move is lost in a race with
    the object's loading; UNVERIFIED). Since 0.34 boxes are created in place with
    `TESDataHandler::CreateReferenceAtLocation`, and `Maintain` logs any box drawn away from its spot. A safety hold must
    always have a time limit (0.33's hold froze him for good).
28. **The space's size (5d-7c, owner's tests of 0.33 to 0.35):** each time he walked past the first patch of terrain
    placed, Skyrim threw him to `RP2_MinecraftSpace`'s arrival marker, as with a player leaving an interior cell's physics
    bounds; the cell held only the marker. 0.35 blamed going below height 0 and was wrong (thrown back at height 8,890
    too). Since 0.36 the importer puts 8 tiny solid boxes at the cell's corners, 20,000 units out (`TerrainSpace.cs`),
    and the anchor is his section again. That the corners fix it is UNVERIFIED (from modders' reports; one says a hard
    limit sits near 25,600 units up). A jump over 5 blocks in a frame is logged and undone; the third in 2 s ends the visit.
    Confirmed by 0.36's test (250 blocks walked, no throw). A death or save load during the visit (Skyrim reloads the save
    when he dies, for example from Skyrim's fall damage) also looks like such a jump: since 0.38 the visit ends instead.
29. **Minecraft's server corrects moves silently (5d-7, owner's test of 0.37):** `ServerGamePacketListenerImpl` sends a
    player back, with no log line, when a move makes his box touch a block it did not touch before
    (`isEntityCollidingWithAnythingNew`); only "moved wrongly" and "moved too quickly" are logged, and the owner of a
    single-player world skips the speed check. Skyrim's body differs a little from Minecraft's box, so jumps onto blocks
    and landings stuttered. `ServerMoveCheckMixin` skips it for players whose client sent `DragonbornVisitPayload(true)`
    (`DragonbornGuest`, per player since 0.39 so it works in multiplayer; cleared on disconnect).
30. **Skyrim can refuse to create objects (5d-7c, owner's test of 0.38):** pressing J again 5 s after leaving the space,
    `CreateReferenceAtLocation` returned nothing for all but one box (cause UNVERIFIED; the cell may not have been attached
    yet). Since 0.39 the move waits for `SpaceCell()->IsAttached()`, each box records whether all its pieces exist, refused
    boxes are tried again every frame, and a section is solid only when every box exists. Never treat "nothing placed" as
    ready; a hold that cannot get ground ends the visit (never drops him).
31. **Re-centring (5d-7, 0.39):** the anchor moves by whole sections; the copy is built at `Origin(key, shiftX, shiftZ)`,
    then in one frame he, `gSafe` and `gLast` move by (-shiftX, +shiftZ) blocks (Skyrim y is Minecraft -z) and the old
    boxes go. Terrain messages wait during it, and refused boxes are not retried then (the copy would miss them).
32. **Skyrim's placed water (5d-8 research, measured in `Skyrim.esm`):** an activator with a water type; its mesh
    (`Water1024.nif`) has a water-shader plane at the origin and a `bhkSPCollisionObject` > `bhkSimpleShapePhantom`
    (layer `SKYL_WATER`) > `bhkTransformShape` > `bhkBoxShape` whose top is the surface: the box is the swimmable volume.
    Nexus Mods pages refuse automated reading (403); read the game's own data with a Mutagen or NiflySharp probe instead.
    5d-8a confirmed ours in the space: Skyrim's water height is exactly the box's top, and a disabled object is dry.
33. **Minecraft's water (5d-8b):** every water box's top must be the real surface, so `sectionWater` follows a column
    above its section to the surface; boxes of two stacked sections overlap, which is fine. The game test's player
    stands on a chunk border: anything it checks can arrive as one box per section, so checks count columns, not boxes.
34. **Placed water objects made by the hundred do not work (0.41 to 0.44):** drawn in place and registered in Skyrim's
    water system, but their swim boxes (phantoms) sat 2,000 to 2,800 units away; one placed at a time works. Moving the
    piece again did not move its phantom; Disable and Enable made the water flicker. Since 0.45 no water objects: Skyrim
    is told the water height each frame (0.45 `ProcessInWater`: ignored; 0.46 the space cell's own water height, moved
    each frame: ignored too). 0.47 back to pieces, made 4 a frame: mostly worked. 0.48: two pieces follow him
    (`McWater.cpp`); each hand-over lost his water for exactly one frame: **switching off the piece he is in takes his water
    away even if another piece is already on around him**; swimming from one piece into the one beside it is fine. 0.49 log: crossing from one piece into the one beside it also costs one frame (no piece moved). **0.51 border test: Skyrim's own Water1024 does the same** (one frame lost about 2 blocks past each join, when he fully leaves the old piece): it is the engine, not our object. A piece switched on around him (not walked into) takes about 50 frames to count. **Papyrus TranslateTo moves placed water's look, not where Skyrim counts it as water** (0.52: swimming stopped about one piece-width on): that is `TESWaterObject::multiBounds` (BSMultiBoundAABB, centre in world coordinates, set when switched on); 0.53 moves that centre with the piece: not enough (0.53 test). The engine swim box per placed water is `BGSWaterCollisionManager::bhkPlaceableWater` in the reference's `ExtraWaterData::unk18` (CommonLib has its Update, GetTransform, RefreshOverlaps, NotifyCollidableExited). 0.54 intercepted NotifyCollidableExited (Detours) and called RefreshOverlaps on the pieces he is still in: **crashed at the first join** (do not call RefreshOverlaps inside the exit step). 0.55 calls NotifyCollidableEntered for the player only, inside __try/__except; the glide test calls Update each frame. 0.50: 16 x 16 pieces in two layers shifted half a piece, and the lost frame carried over (his up or down movement goes on, no gravity). 0.49: a
    5 x 5 grid of 8 x 8 pieces, the piece he is in is never switched off or moved. The phantom reading below proved wrong (it said "off" for pieces that worked). Reading a phantom's place: node
    `collisionObject` -> `bhkNiCollisionObject::body` -> `referencedObject` as `hkpShapePhantom` -> `motionState`
    (Havok units, times 69.99).
19. **Long heredocs in the Bash tool** can fail with "unexpected EOF while looking for matching quote" (apostrophes in
    Java comments): write whole files with the editor tool instead.

35. **Water joins (5d-8b, 0.41 to 0.58):** swimming from one placed-water piece into another costs Skyrim one frame of water, Skyrim's own Water1024 too; nothing we tried removed it (grids, overlap, following pieces, TranslateTo, moving the water system's area, hooking bhkPlaceableWater::NotifyCollidableExited: the player's exits never pass through it, only other references'; RefreshOverlaps inside that hook crashed). The glide piece's collision chain is BSFadeNode -> bhkCollisionObject -> bhkRigidBody -> hkpRigidBody (not a phantom). So 0.58 uses one big piece (512 x 512 x 64, TerrainWater.BigWaterId) in the middle of the space: the space re-centres him within 150 blocks, so he never crosses a join. Record: `docs/research/minecraft-water-swim-gaps-summary.md`. Each height change is still a hand-over (a dip), so in the water the height may only change near the surface (0.59: a deep cave beside water 1 block higher made it flip).
36. **Skyrim plugin, Windows headers (5d-6a):** `far` and `near` are empty macros from `Windows.h` (in the PCH): a
    variable named `far` gives baffling syntax errors. `NiBinaryStream::binary_read` is protected; read a game file
    through `BSResourceNiBinaryStream::stream` (its `totalSize` and `DoRead`), as `DragonbornExporter.cpp` does. A global
    `std::thread` still running when Skyrim quits ends the game with an error: detach worker threads.
    **Never use CommonLib's `VertexDesc::GetSize()`:** it counts 16 bytes for a position even when positions are 3 half
    floats (8 bytes), which most character meshes use; the vertex size is the description's low 4 bits x 4 (plugin 0.61
    read every vertex after the first from the wrong place and filled Minecraft's screen with spinning triangles).
    Also, in memory Skyrim keeps positions as 4 floats even when the flag says half floats (0.62 test: size 28, flags
    0x1b): tell the size by where the next attribute starts (16 or 8), as `DragonbornExporter.cpp` does.
    Skin partitions (0.64 dump): triangle lists hold whole-shape vertex indices; partitions share vertices (do not give a
    vertex one partition); the partition tables (vertexMap, bonePalette, weights) are complete; there is no whole-shape
    index copy (rawIndexData null). Skin bones the skeleton lacks are null in `NiSkinInstance::bones`: move them to the
    nearest existing bone. Offline check from a dump: `scripts/glb-writer-check/DumpRebuild.cpp`.

37. **Messages that belong together (5d-6a, 0.68):** Skyrim wrote his place and facing (visit) during the game update but his
    pose at Present; Minecraft draws about twice per Skyrim frame, so it sometimes drew the new facing with the old pose and
    he twitched while moving or turning (owner: only after J). Write things Minecraft combines at the same moment
    (`McBlockCollision::PublishVisit`, right after `PoseSender::Frame`).

38. **Minecraft turns the body after the head (5d-6a):** while he visits, the head follows our camera (Skyrim's), and Minecraft's
    tick swings the body when head and body are over about 50 degrees apart; setting the body back each frame made him
    shake with the camera at his front side (owner's test of 0.68). The drawer takes Skyrim's heading directly while he
    visits (`DragonbornControls.visitBodyYaw`).

39. **Mouse button numbers differ (6c-2, owner's test of 0.72):** Minecraft 26.3 numbers buttons as SDL does (1 left, 2
    middle, 3 right; `InputConstants.MOUSE_BUTTON_*`), Skyrim as DirectInput (0 left, 1 right, 2 middle). Translate between
    them (`DragonbornControls.onMouseButton`); passed through as is, left click blocked. Menus drawn partly in 3D (skills,
    map) are not in the interface picture: `SkyrimInterface.cpp` sends the whole frame while one is open.

40. **Skyrim's control map (6c-2, owner's test of 0.73):** readable as plain text inside `Skyrim - Interface.bsa`
    (`grep -a`; the PC table is the one with keyboard codes such as `Forward 0x11`; the earlier tables are gamepads). Mouse
    movement is button 0xA (Look in gameplay, Cursor in item menus, favourites, map and the cursor context); the inventory's
    own context maps nothing, so an injected button's label must come from the first context down the stack that maps it.

41. **The inventory's 3D item (6c-3, plugin 0.75 to 0.84):** `Inventory3DManager::Render` (Address Library 50882 / 51755)
    draws the item's geometry straight onto the screen in a bind of the screen plus a second target (one draw of thousands
    of indices), then runs full-screen passes (reading the screen and depth) into other screen-sized targets, one of which
    fills Skyrim's sky, and pastes the result back onto the screen. Take only multi-target binds of the screen, and in them
    only draws of more than 6 corners (`SkyrimInterface.cpp`); every other choice brought in the world, the sky or a
    helper image. Diagnose only with an item loaded (`loadedModels[0].spModel`): records taken a fixed time after the menu
    opened had no item and misled two runs. TAA jitter is turned off during Render (`haltonSequence`); edge pixels still
    shimmer a little (accepted by the owner).

42. **Shaders in the test client (November 20):** Iris and Sodium come from Modrinth's Maven as `localRuntime` in
    `adapters/minecraft/build.gradle` (loaded by `runClient`, never in our jar). The pack sits in `run/shaderpacks/` and is
    switched on in `run/config/iris.properties` (both ignored by Git; re-download from `third_party/iris-sodium.md` on a new
    PC). Iris's keys K, O and R are Minecraft's outside a visit. The automated game test runs in a fresh folder without the
    pack, so it checks our mod without shaders only.

43. **Iris flattens quads (shaders, November 20):** Iris 1.11.7 keeps a mod's per-vertex normals only for triangles; for
    quads it writes one face normal (`MixinBufferBuilder.fillExtendedData`). Smooth models (the Dragonborn) must be drawn
    with a triangle pipeline (`DragonbornRenderTypes`), never as quads with a repeated corner, and a custom pipeline must be
    registered with Iris for both passes (`IrisApi.assignPipeline` and `assignPipelineShadow`, by reflection: Iris is only in
    the test client; without the shadow one his shadow was stretched lines). Iris's public API is
    in its jar under `net/irisshaders/iris/api/v0` (read it with `javap` from the Gradle cache).

44. **Skyrim skin has no usable vertex normals (November 20):** body, hands and head are lit by a model-space normal map,
    so their vertex normals are meaningless (agreement with faces about 0.0). Anything that lights by vertex normals
    (Iris; Minecraft too) needs normals made from the shape: `DragonbornExporter.cpp` replaces any shape's normals that
    agree below 0.5. Check a file with `scripts\gltf-check.cmd` (prints "normals agree" per material; good is near +1).
    The importer's `dragonborn.glb` has the same problem (-0.16 overall), if it is ever drawn again.

45. **Actors in the space cell (6d-1, owner's test of 0.87):** the space cell has no navmesh, so any actor whose AI runs
    there path-finds into a crash (`MovementControllerNPC`, SkyrimSE.exe+0783642). Switch AI off right after creating
    the actor (`EnableAI(false)`), never later. Not enough on its own (0.88 still crashed): place actors with
    `PlaceObjectAtMe` (not `CreateReferenceAtLocation`) and set `kMovementBlocked` (0.89, untested). Crash reports: `Documents\My Games\Skyrim Special Edition\SKSE\crash-*.log`.

46. **Input listeners run on worker threads (November 22):** Skyrim calls `BSInputDeviceManager` event sinks on its worker
    threads (our log: six threads in one session; the main thread, which loaded the plugin, among them). Never create, move
    or delete game objects there: note what happened and queue the work with `SKSE::GetTaskInterface()->AddTask` (main
    thread)... NO: in Skyrim 1.6.1170 SKSE's task queue ran on five worker threads too (0.91 crashed the same way). Use a hook on
    the main-loop update (`MainUpdateHook` in `McBlockCollision.cpp`, Address Library 35551 + 0x11F / 36544 + 0x160, a call
    checked to be E8 before patching; since 0.92). `MainThreadFrame` logs its thread and warns if it ever changes.
    Making and moving actors from the listener crashed six times (`MovementControllerNPC`). Still to review the same way
    (older test tools): the key listeners in `AvatarRender.cpp` (Y), `BlockTest.cpp` (K, L), `PoseTest.cpp`, `Travel.cpp`
    (O, H) and `SteveControls.cpp`. Input injection after a device's Poll (`DragonbornControls.cpp`) is meant to be there.

47. **Never delete actors we placed (owner's experiment, November 22, key N):** in Skyrim's world and in the Minecraft
    space, our stand-ins and vanilla people placed with `PlaceObjectAtMe` survive staggering, with AI on or off, and survive
    `Disable()`; `Disable()` plus `SetDelete(true)` crashed in their movement controller (SkyrimSE.exe+0783642), the crash
    the visit hit whenever a mob left range. `McMobs.cpp` only disables a stand-in it no longer needs and reuses it for the
    next mob (0.96). The space cell needs no navmesh for this. Keys forwarded from Minecraft do not show in
    `BSWin32KeyboardDevice::IsPressed`: check `DragonbornControls::KeyHeld` too (Shift+J, Shift+N from Minecraft's window).


48. **Measuring his hits on stand-ins (6d-2, November 22):** `McMobs.cpp` reads each stand-in's health loss per frame, so the
    pool must never regenerate (HealRate and CombatHealthRegenMultiply set to 0) and must be far bigger than any one hit
    (1,000,000, bar floor 0.1%). Arrow hits from him came with no projectile in `TESHitEvent` in the owner's test of 0.97
    (all were logged as melee): the bow or crossbow as source also counts as a projectile. The input ring has one writer
    during a visit, the main thread (McMobs): input-thread code only notes state (`DragonbornControls::ActivateHeld`).
    Dying mobs stay in Minecraft's mob table with health 0, or Skyrim's enemy bar keeps the mob's last health.

49. **Never block Minecraft's render thread for long during a visit (owner's test of 0.98):** Skyrim's `Driving()` lets go of
    every held key and button when Minecraft has not written a frame for 1 s (it was 250 ms, and a 305 ms appearance load
    made the bow fire at once). Heavy work (reading a .glb, decoding textures) goes to `Util.backgroundExecutor()`; only GPU
    uploads stay on the render thread (`DragonbornModel.read`, then `upload`).

50. **Mob hits on the visiting Dragonborn (6d-3, plugin 1.0.0):** Minecraft's damage is cancelled in `Player.actuallyHurt`
    (`PlayerHurtMixin`), which runs after the hurt cooldown, difficulty and shield, and before armour; cancelling earlier
    (in `hurtServer`) would lose the cooldown, so lava or many mobs would hit every tick. The kill on his death goes through
    `hurtServer` with `DragonbornCombat.killing` set, so the normal path (totem, death message, death screen) runs.
    SteveCombat's player-update hook drains the event ring every frame and used to drop everything while Steve is not shown:
    any new Minecraft-to-Skyrim event must be passed on there (`McMobs::QueueEvent`). A Minecraft mixin applies when its
    target class first loads: the title-screen startup check does not prove a mixin on `Player` or other world classes;
    `gradlew runClientGameTest` (opens a world) does.
51. **`Actor::IsDead()` is true for an essential player who is down (1.0.1):** with essential on, his kneel still counts as
    dead, so any "he died, end the visit" check must skip while `McMobs::Dead()` or `IsBleedingOut()` (the old check in
    `McBlockCollision` ended the visit the moment Minecraft's death began). Search for `IsDead()` before adding death logic.
    Setting only the actor's boolFlags kEssential does NOT stop the player's death (1.0.1: life state Dying, then Dead);
    set the base record's flag (`TESNPC` actorBaseFlags kEssential, as Papyrus `ActorBase.SetEssential`) (1.0.2).
52. **Skyrim Together Reborn (prototype 3):** its client is linked into `SkyrimTogether.exe`, which loads SkyrimSE.exe into
    its own process (so `GetModuleHandleW(L"SkyrimTogether.exe")` tells whether it runs). It skips
    `BSInputDeviceManager::PollInputDevices` whenever Skyrim's window is not in front, which stops all keys we hand to
    Skyrim in the background (`StrCompat.cpp` answers its front-window check during visits). It also hooks Direct3D and
    input itself: install our hooks one per Detours transaction and log each, so one clash does not hide the rest. Its own
    death system makes the player essential on the base record (our McMobs log said "base record essential before: true").
    Detours fails with error 8 on functions inside Skyrim's code under STR (no free memory within 2 GB for its trampoline);
    hooks in DLLs (user32, d3d11) still work. Inside Skyrim's code use a function-table entry (`REL::safe_write`) or call
    sites with SKSE's trampoline (`write_call`), which is set up early. Under STR, Skyrim also reads the REAL keyboard and
    mouse in the background, so keys handed over from Minecraft came twice (toggles undid themselves); DragonbornControls
    skips Skyrim's own device reads whenever he visits and Skyrim is not in front (1.0.9; 1.0.5 skipped them only while
    Minecraft drives, so keys typed into Minecraft's chat reached Skyrim).

53. **The launcher (hub/ReadyPlayer2.Hub, L1):** it runs the hub, so the old console hub and the launcher cannot run at
    once (port 47682; the launcher shows "HUB NOT RUNNING" in red). It starts batch scripts in a hidden window with only
    stdout and stderr redirected: redirecting stdin breaks `timeout /t` ("Input redirection is not supported"), and a
    `pause` in a hidden window waits forever, so scripts skip `pause` when `RP2_NOPAUSE` is set. Quote a script path for
    `cmd.exe` as `/s /c ""path" arg"`. The class `Hub` lives in namespace `ReadyPlayer2.Launcher` (a namespace
    `ReadyPlayer2.Hub` would clash with it). Avalonia 12: TextBox hints are `PlaceholderText`; Press Start 2P is drawn on
    an 8-pixel grid, so keep its sizes at 8, 16, 24 or 48 (12 only for long detail lines); stars behind small text made
    it hard to read, so text-heavy screens sit on the `backdrop` panel.
54. **Characters and quick-play (launcher L2a):** Skyrim's save file names carry the character id in the second field,
    but several characters can share id `00000000` (seen on this PC), so the launcher groups by id and hex name
    together. The save header's screenshot is RGBA with alpha 0: set alpha to 255 or the picture is invisible. Minecraft's
    `--quickPlaySingleplayer` takes the world's **folder** name, and its log then prints the world's own name
    (`ServerLevel[New World]` for the folder `New World (1)`): check which folder's `level.dat` changed, not the log.
    Through Gradle, pass it as one cmd argument with the world in single quotes: `runClient "--args=--quickPlaySingleplayer
    'New World (1)'"` (checked November 23: the test client went straight into that world in about 10 seconds).
55. **Checking "ready" (launcher L2b):** the launcher **rewrites** `%LOCALAPPDATA%\ReadyPlayer2\hub.log` each time it
    starts, so search the whole file (for "is ready"), never "the part after the old length" (a check on November 24
    waited 5 minutes for a line it could not see). Start Gradle from PowerShell with `Start-Process gradlew.bat
    -WorkingDirectory ...`; `cmd /c "cd /d ... && gradlew.bat"` inside `Start-Process` lost the folder and failed. Tell
    the owner before launching games for a check, cap waits at 2 minutes, and close what was opened.
56. **Skyrim behind another window (Dragonborn visits):** with vsync on, Present took 30 ms of each 47 ms frame while
    Skyrim's window was hidden behind Minecraft's (~21 fps); presenting with sync interval 0 while visiting and behind
    gave ~57 fps (plugin 1.0.13). Opting out of Windows' power and timer throttling (1.0.12) did not help by itself but
    stays. The "Visit speed" line in Skyrim's log (every 10 s during a visit) shows fps and time in Present.
    **Do not blend his place or the camera place in Minecraft** (mod 0.3.4, `VisitSmoothing`, reverted in 0.3.5): with the
    camera direction unblended but its place blended, dragging the camera left "tracers" on everything (owner, November
    24). A future fix for fast falls must keep place and direction from the same Skyrim frame.
57. **Checking sessions on one PC (launcher L3a):** `ReadyPlayer2.exe --host local --show play` hosts on 127.0.0.1 only
    (no Windows firewall question), and `ReadyPlayer2.exe --instance 2 --join 127.0.0.1` starts a second launcher with its
    own ports (+10: bridge 47692, session 47693) and folder (`%LOCALAPPDATA%\ReadyPlayer2\instance-2\`) that joins it.
    Read both `hub.log` files for "JOINED" and "LEFT", then close both. Real hosting (HOST button) listens on every
    address, so Windows asks once to allow it through the firewall: the owner must answer that prompt.
58. **Building Skyrim Together (launcher L3b; recipe in `third_party/skyrim-together.md`):** run xmake from PowerShell
    with `-p windows` (from Git Bash it picks "msys" and fails), and remove `NoDefaultCurrentDirectoryInExePath` from
    the environment first: Claude Code's shells set it, and then `cmd` cannot run DirectXTK's `CompileShaders.cmd` from
    its own folder. Keep our change in `third_party/skyrim-together-connect.patch` (re-apply it to a fresh clone).
59. **Minecraft sessions (launcher L3c):** the integrated server starts with the account check on
    (`setUsesAuthentication(true)`); the test client has no real account, so `WorldShare` turns it off before
    `publishServer(MultiplayerScope.LAN, false, port)`, in the development setup only. Two `gradlew runClient` at once in
    `adapters\minecraft` work (checked November 25: a second client with `--username JoinerSam --quickPlayMultiplayer
    '127.0.0.1:25565'` joined in about 20 s), but they share `run\` and the hub: `run\logs\latest.log` is locked by the
    first, so capture each client's output to its own file (`> file 2>&1`) and read those, and both connect to the same hub
    as "minecraft", replacing each other (the open/closed flips in `hub.log` then are expected, only on one PC). From Git
    Bash `cmd //c gradlew.bat` is not found; start Gradle from PowerShell (`Start-Process cmd.exe` with the full path).
60. **Skyrim Together's menu (launcher L3d):** it is an Angular web page (`Code/skyrim_ui`), not part of the xmake build;
    rebuild it with the portable Node.js in `Tools\` (put its folder first on PATH; pnpm 9 is installed inside it) and
    copy `dist\UI` over `Data\SkyrimTogetherReborn\UI`. A change to the game-to-menu events needs both sides: the C++
    `ExecuteAsync("name", args)` and `skyrimtogether.on('name', ...)` plus its typing in `src/typings.d.ts`.
61. **Prism Launcher (launcher L4a; `hub/ReadyPlayer2.Hub/Prism.cs`):** installed with winget for this Windows user
    (`%LOCALAPPDATA%\Programs\PrismLauncher`), data in `%APPDATA%\PrismLauncher` (`prismlauncher.cfg` once its first-start
    setup is done, `accounts.json` once signed in; never print that file, it holds tokens). Our instance:
    `instances\ReadyPlayer2` (worlds in `minecraft\saves`, game log in `minecraft\logs\latest.log`, Prism's own log in
    `logs\PrismLauncher-0.log`). Prism's INI files read a backslash as an escape, so paths in `instance.cfg` use forward
    slashes. The first start downloads Minecraft, Java 25 and assets (about 2 minutes); later starts reach "connected" in
    about 7 s. Check without clicking: `ReadyPlayer2.exe --start minecraft [world folder]`; stop the game by its command
    line (`*instances*ReadyPlayer2*`), then Prism, then the launcher. Bash heredocs and sed lost `'\'` in C# twice: use
    the editor tools (or `Path.DirectorySeparatorChar`) for backslashes.
62. **The player package (launcher L6a; `hub/ReadyPlayer2.Hub/Install.cs`, `scripts\build-package.ps1`):** the program
    is "development" when `MASTER_DESIGN.md` is above it, "installed" when `package.json` is beside it, so never run
    the gathered `Tools\package\app` to test the installed mode (it sits inside the project and counts as development):
    install it into the scratchpad. The launcher no longer runs `start-skyrim-test.cmd` (`SkyrimStart.cs` does its
    work); the RP2 3 and 3T shortcuts still use the script, so a change to the start order goes in both. The packaged
    Prism is started with `--dir %LOCALAPPDATA%\ReadyPlayer2\prism` (portable.txt removed); Prism writes
    `prismlauncher.cfg` the moment it opens, so only `accounts.json` shows that setup and sign-in are done. A shell
    whose working folder is inside `Tools\package\app` locks it and the script cannot remove it: `cd` out first. sed
    lost a backslash in a Markdown path too (third time): use the editor tools for any text with `\`.
63. **The setup screen (launcher L6b; `Setup.cs`):** check its fixes without the owner's games: install the package into
    the scratchpad, make a stand-in "Steam Skyrim" folder (any exe renamed `SkyrimSE.exe`, a few files), then
    `scripts\launcher-screenshot.ps1 <png> -Exe <installed exe> -Extra "--instance","2","--setup-source","<folder>","--setup-all" -Wait 30`
    (copy, SKSE and files run; the Prism line opens Prism's window: close it). `--setup-qr` shows Steam's QR code without
    signing in. Delete `instance-2\settings.json` and `%LOCALAPPDATA%\ReadyPlayer2\prism` afterwards. `CheckAll` skips
    lines marked Working, so a fixed line must leave that state before the recheck (it stayed "copying 0%" once).
    DepotDownloader takes several `-depot`/`-manifest` ids in one run although its help shows one; its QR code is printed
    as two characters per square (non-space = dark) after a line ending "QR code:", and its Steam Guard questions end
    without a new line, so its output is read character by character.
    The sampling line (L6b-2) is checked with `--setup-fix sample` on an installed package with `instance-2\settings.json`
    holding `{"SkyrimCopy": "<scratch folder with an exe named SkyrimSE.exe>"}`: it reads the real Steam Skyrim and writes
    into `%LOCALAPPDATA%\ReadyPlayer2\cache` (the installed layout's cache; remove `skyrim\shouts`, `shout_settings.json`,
    `character.json` and `minecraft` there afterwards, never `skyrim\avatar\live`, the plugin's). Prism's library entries
    have Maven names and no paths, and LWJGL is a separate description (`meta\org.lwjgl3`); Prism's and Mojang's Java 25
    ("java-runtime-epsilon") include `jdk.compiler`, so the model tool runs from source with either.
    **DepotDownloader's two streams (owner's L6c test, November 26):** its Steam Guard questions, "Use the Steam Mobile
    App to confirm" and sign-in errors go to its **error** stream (`ConsoleAuthenticator.cs`, 3.4.0); QR codes and
    progress to the normal one; both are read character by character. Every QR refresh (about every 20 s) prints "The QR
    code has changed:" and then "Use the Steam Mobile App to sign in with this QR code:", so a heading line always starts
    a fresh picture, and a QR row has no letters or digits. Check questions without Steam: `set RP2_DEPOTDOWNLOADER=
    C:\ReadyPlayer2\scripts\fake-depotdownloader.cmd`, then `--instance 2 --setup-fix version` (answers "TEST1" by itself);
    check QR refreshes with `--setup-qr -Wait 75` and count "QR code N shown" in `instance-2\hub.log`.
    **The copy is made only when `ReadyPlayer2-copy.txt` is in it** (written last by MakeCopy; the hand-made development
    copy is the one exception). Never judge "made" by a file that is copied early: setup and the Skyrim start then
    disagreed (owner, November 27). Setup and the start must read the copy's place the same way (Settings.SkyrimCopy).

64. **Group travel (launcher L4b):** a host and a joiner on one PC (`--host local --run "where minecraft"`, then
    `--instance 2 --join 127.0.0.1`) check the session part only: games always connect to instance 1, so following with
    games needs two PCs. Minecraft's `--quickPlaySingleplayer` cannot make a world (a missing one shows an error screen),
    so a new world comes from our mod (`WorldStart.java`, bridge `start` with `world`); check it with
    `ReadyPlayer2.exe --make-world "RP2 check" --start minecraft` (through Prism: about 25 s), then stop the game by its
    command line (`*instances*ReadyPlayer2*`), Prism and the launcher, and delete `saves\RP2 check` in the Prism instance.
    In a lambda with a parameter named `_`, `_ = Task(...)` assigns to that parameter (CS0029): name it.

65. **Releases and updates (launcher 0.8.0):** `scripts\publish-release.ps1` (GitHub CLI `gh`, installed with winget
    in `%LOCALAPPDATA%\Microsoft\WinGet\Packages\GitHub.cli_*\bin`, signed in by the owner) tags the package's commit
    and makes the release; every release needs a higher `<Version>`. The updater reads `releases/latest` without
    signing in, so it sees nothing while the repository is private. **Any test that starts the installed launcher
    without `--instance 2` opens a window on the owner's screen as the real launcher:** close it by its process path
    right away (`Get-Process ReadyPlayer2 | Where Path -like '*rp2-install-test*'`), and say so first.

66. **A hook in kernel32.dll misses mods that import from an API set** (`api-ms-win-core-*.dll`, straight to
    KernelBase.dll): Community Shaders under Skyrim Together failed that way. Check where a DLL imports a function from
    with `dumpbin /imports` (Visual Studio Build Tools, `Hostx64d`), reading the DLL name line above each function.
    To see what a call returns inside the running game, a TEMPORARY log line in our plugin is quicker than guessing.

67. **Skyrim from an MO2 modlist (CSVO; launcher 0.8.3, `Modlist.cs`):** MO2 2.5's command line is
    `ModOrganizer.exe [-p profile] run -e -a "<arguments>" "<program title>"` (source: `src/commandline.cpp`); `-a`
    **replaces** the configured arguments, so `--exePath` must be given again. MO2's ini values look like
    `selected_profile=@ByteArray(BottleRim)` and `gamePath=@ByteArray(C:\\Modlists\\...)` (backslashes doubled). A profile
    with `LocalSaves=true` / `LocalSettings=true` (its `settings.ini`) keeps saves in `profiles\<p>\saves` and its own
    `skyrim.ini`/`skyrimprefs.ini`; CSVO's bAlwaysActive is in `skyrim.ini`. Check the launcher side without starting
    the game: `instance-2\settings.json` with `{"SkyrimFromModlist": true, "SkyrimModlist": "C:\\Modlists\\CSVO"}`, then
    `scripts\launcher-screenshot.ps1 <png> -Show setup -Extra "--instance","2"` (also `-Show characters`); delete the
    file afterwards. Avalonia 12: `TryGetFolderFromPathAsync` takes a `Uri`; `TryGetLocalPath` is in
    `StorageProviderExtensions`.

## Ways to check work without the owner

- Self-checks in code that print one line in the log, with the expected value in the text (bind check in the importer;
  "median bone turn" and "head at" in Minecraft's pose receiver). Ask the owner for that line.
- `scripts\gltf-check.cmd` for any avatar file.
- A plain-Java check against jglTF with the Gradle cache's jars on the class path (convert paths with `cygpath -m`)
  confirmed the Minecraft loader and skinning maths in 5d-2.
- Owner's rule: the owner runs in-game tests personally; do not set up automated input or screenshot tools in the games
  unless the owner asks (asked once, November 16, not yet answered).
- `scripts\pose-check.ps1`: Minecraft's pose sender maths against `steve.glb`, using Minecraft's own classes from the
  launcher install (no game started). Must print 0 differences; keep `scripts/pose-check/PoseCheck.java` in step with
  `StevePoseSender.java`.
- `scripts\check-all.ps1` (add `-GameTest` for the automated Minecraft screenshots): **not after every change** (owner,
  November 20, 2026: only when there is a reason). After a change, build only the part that changed. Reasons to run it: a
  change to something several parts share (the avatar link layout, avatar files, the importer, terrain or water boxes),
  before the owner merges a branch into `main`, a new contributor's setup (`docs/setup.md`), or a failure nobody can
  explain. Then look at the screenshots. Still add a check there for every new self-check or pitfall.
- `scripts\glb-writer-check.cmd`: the Skyrim plugin's appearance-file writer (`GlbWriter.cpp`: DDS to PNG, skinned .glb)
  built with the plugin's own libraries and checked offline (part of `check-all.ps1`). The live export itself needs
  Skyrim: its log lines "Exporter: revision N: ... shapes ... skipped ..." and "Exporter: wrote ...", and Minecraft's
  "His look from Skyrim (revision N) loaded"; then run `scripts\gltf-check.cmd` on the newest file in
  `%LOCALAPPDATA%\ReadyPlayer2\cache\skyrim\avatar\live`.
- `scripts\collect-logs.ps1`: after the owner tests, read the logs with it (short, repeats folded).
