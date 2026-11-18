# SkyCraft (reused code, MIT)

- Source: https://github.com/chasmlol/SkyCraft, branch main as of November 14, 2026 (last push October 1, 2026; release v0.1.2).
- License: MIT (full text below). Compatible with our GPL-3.0: the notice must stay with the copied code.
- Used for: step 5b, Steve in Skyrim by geometry streaming (master design 4.4 item 1a; `docs/research/avatar-rendering.md`).
- Files adapted into `adapters/minecraft/src/client/java/readyplayer2/minecraft/client/`:
  - `avatar/AvatarExporter.java` (from `render/AvatarExporter.java`; scene, ragdoll and block-entity capture removed; captures in first person too)
  - `avatar/SkyAtlas.java` (from `render/SkyAtlas.java`)
  - `avatar/AvatarLink.java` (shared-memory open and render-ring writer, from `link/SkyLink.java`)
  - `mixin/RenderSetupAccessor.java`, `RenderTypeAccessor.java`, `TextureBindingAccessor.java`, `TextureManagerAccessor.java`, `SpriteContentsAccessor.java`, `TextureAtlasAccessor.java` (from `mixin/`)
- Step 5e-1, adapted (being Steve in Skyrim: input to Minecraft, Minecraft's HUD over Skyrim):
  - Minecraft: `avatar/OverlayExporter.java` (from `client/FrameExporter.java`), `avatar/SkyrimInput.java` (from `client/InputBridge.java`), `mixin/WindowFocusMixin.java` (from `mixin/WindowMixin.java`), `mixin/InputConstantsMixin.java` (from `mixin/InputConstantsMixin.java`); the overlay and input-ring parts of `AvatarLink.java` (from `link/SkyLink.java`)
  - Skyrim: `src/Overlay.cpp` (from `skse/src/Overlay.cpp`), `src/SteveControls.cpp` (input routing, scan-code table and HUD hiding from `skse/src/Input.cpp` and `skse/src/Game.cpp`)
- Step 5e-4, adapted (Minecraft movement for Steve in Skyrim):
  - Skyrim: `src/SkyrimCollision.cpp` (from `skse/src/Collision.cpp`: triangles only; voxels and digging left out), `src/StevePuppet.cpp` (from `skse/src/Game.cpp`: teleport handshake, puppet, Skyrim takeover, sneak sync, tick interpolation), the visit state and collision ring in `src/AvatarLink.cpp` (from `skse/src/Link.cpp`)
  - Minecraft: `visit/SkyTri.java`, `visit/TriCollider.java` (copied from `world/`), `visit/SkyrimCollision.java` (from `world/SkyCollision.java`, triangles only), `visit/SkyrimCollider.java` (from `client/SkyCollider.java`), `visit/SteveVisit.java` (from `client/SkyClient.java`), `mixin/EntityCollideMixin.java`, `mixin/WaitingForPlayerChunkMixin.java` (client), `mixin/PlayerEdgeMixin.java`, `mixin/MinecraftServerFlightMixin.java` (main); the away dimension type follows `data/skycraft/dimension_type/mirror.json`
  - Water (5e-4): Skyrim `WriteWaterGrid` in `src/StevePuppet.cpp` (from `skse/src/Game.cpp`) and the water grid in `src/AvatarLink.cpp` (from `skse/src/Link.cpp`); Minecraft `main/.../visit/SkyrimWater.java` (from `world/SkyWater.java`, limited to the away dimension), `mixin/EntityFluidInteractionMixin.java`, `mixin/EntitySwimMixin.java` (main; copied with renames). `FlowingFluidMixin` (placed water flowing over Skyrim ground) left out for now.
- Step 5e-2, adapted (combat at Minecraft's pace):
  - Skyrim: `src/SteveCombat.cpp` (from `skse/src/Combat.cpp`: hit sink, health-damage hook, refunding Skyrim's damage, actor table, hits through Skyrim's own hit code; lava and fire blocks, explosions, skill training, stuck arrows and combat diagnostics left out; death changed to master design 4.12 item 7, return to the arrival spot instead of Skyrim's death and reload); actor table and event ring in `src/AvatarLink.cpp` (from `skse/src/Link.cpp`)
  - Minecraft: `main/.../combat/SkyrimActorEntity.java` (from `combat/SkyrimActorEntity.java`, plus an owner so only that visitor can hit it), `main/.../combat/SkyrimCombat.java` (from `combat/SkyCombat.java` and `mixin/ServerPlayerMixin.java`; fed by messages from the client instead of reading the link on the server; defence skill training left out; Minecraft's death skipped while visiting), `mixin/ServerPlayerCritMixin.java` (from `mixin/ServerPlayerMixin.java`), `client/.../visit/SkyrimPeople.java` (from `client/ProxySync.java` and the hurt part of `client/InputBridge.java`); actor table and event ring in `AvatarLink.java` (from `link/SkyLink.java`)
- Step 5e-3, adapted (Steve's footsteps): Skyrim `src/SteveGround.cpp` (from `skse/src/Dig.cpp`: MaterialFor, LandMaterialAt, ModelPath, Contains); Minecraft `client/.../visit/SkyrimGround.java` (the block table of `world/SkyDig.java` materialState)
- Step 5d, adapted then removed (Minecraft blocks in Skyrim's character physics, go/no-go test): Skyrim `src/McBlockCollision.cpp` used `skse/src/DigPhysics.cpp`'s ProcessConstraintsCallback hook and BlockPlanes until plugin 0.23; replaced by real collision objects in 0.24 (November 18, 2026), so no SkyCraft code remains in that file
- Followed, not copied: the render-ring and vertex layout of `protocol/skycraft_protocol.h` (our `AvatarProto.java` and `adapters/skyrim/src/AvatarLink.cpp`). Our shared memory has its own name, so both mods can be installed at once.
- To adapt next (5b-2): drawing in Skyrim's pass from `skse/src/WorldRender.cpp`.

## License text

```
MIT License

Copyright (c) 2026 chasmlol

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```
