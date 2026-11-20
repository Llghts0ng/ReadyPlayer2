# Swimming in placed water keeps dropping out: what we tried (for a second opinion)

## Setup
- **Game and tools:** Skyrim SE 1.6.1170 (AE line), with an SKSE plugin built on CommonLibSSE-NG (C++23, MSVC). Microsoft Detours is available.
- **What we are building:** a mod that lets the Skyrim player walk on Minecraft's real terrain.
  - The player is moved into an empty interior cell, `RP2_MinecraftSpace`. It has no cell water.
  - The terrain arrives as collision boxes. 1 block = 70 Skyrim units.
  - Minecraft's water must become Skyrim water, so the player swims the Skyrim way.
- **Water object:** our own placed-water activators, generated with Mutagen.
  - Each is an ACTI with WNAM = `DefaultIntWaterWaistHeightStill` (0CC7B4).
  - Its NIF copies `Water1024`'s make-up block for block:
    - BSFadeNode (BSX 130)
    - bhkSPCollisionObject (flags 129)
    - bhkSimpleShapePhantom (layer SKYL_WATER)
    - bhkTransformShape (z = -half depth)
    - bhkBoxShape
    - BSMultiBoundNode, holding a BSTriShape plane with BSWaterShaderProperty (flags 196) and a BSMultiBoundOBB
  - Sizes run 1 to 16 blocks per axis. The origin is the surface centre.
  - References are created with `TESDataHandler::CreateReferenceAtLocation`, not persistent.
- **How we measure:** every frame we compare Minecraft's water at the player's feet with `TESObjectREFR::GetWaterHeight()`, which reads `loadedData->relevantWaterHeight`. A "lost frame" means Minecraft has water over his feet but Skyrim reports none.

## Symptom
The player swims, but drops a little at regular intervals. Each drop matches exactly **one frame** in which Skyrim reports no water. Skyrim then picks the water up again on the next frame.

## Established facts (from logs)
1. **One piece by itself always works.** A single piece, created on its own or switched on with Disable → SetPosition → Enable, gives correct swimming at the correct height.
2. **Bulk creation fails.** Hundreds of pieces created in one burst (one per merged Minecraft water box) do not work at first, and newly made pieces fail for a while.
3. **Height alone does nothing.** Telling Skyrim the water height without a piece had no effect. We tried calling `ProcessInWater` directly and setting the cell's `waterHeight` with the `kHasWater` flag.
4. **Leaving a piece costs one frame, even inside another piece.**
   - Swimming out of one piece into an adjacent or overlapping one loses his water for exactly one frame. It happens about 2 blocks past the join, as his body fully leaves the old piece.
   - **Skyrim's own `Water1024DefaultIntWaistStill` (0CC7B3) does the same.** We tested a row of 5 vanilla pieces edge to edge against a row of 5 of ours, on dry ground: one lost frame per join in both.
   - Overlapping layers do not help. We tried a second grid shifted by half a piece.
5. **Switching off the piece he is in costs one frame,** even when another piece has already been on around him for 6 frames.
6. **A piece switched on around him is slow.** If he is not in other water, it takes about 50 frames (0.8 s) before Skyrim counts it. A piece he walks or swims into counts at once.
7. **`TranslateTo` moves the look, not the water.** Papyrus `ObjectReference.TranslateTo`, called on the piece through the VM with a plain ObjectReference script object bound to it, moves the visible water smoothly. Swimming still stops about one piece-width from where the piece was switched on.
8. **Moving the water area is not enough.**
   - Each piece has a `BSMultiBoundAABB` in `TESWaterSystem::waterObjects[i]->multiBounds`. Its centre is in world coordinates, set when the piece is switched on (half-size 560, 560, 0 for a 16-block piece).
   - Moving that centre with the piece every frame did **not** fix point 7.
9. **The joins hook.**
   - We intercepted `BGSWaterCollisionManager::bhkPlaceableWater::NotifyCollidableExited` (REL ID 31314 / 32098) with Detours.
   - Calling `RefreshOverlaps()` (31318 / 32102) on the other piece he is in, from inside that hook, **crashed the game at the first join.**
   - Calling `NotifyCollidableEntered` (31313 / 32097) instead, for the player's collidable only (checked with `TESHavokUtilities::FindCollidableRef`), never ran. The hook only acts on pieces whose `bhkPlaceableWater` we can find, and **for most of our pieces `ref->extraList.GetByType<ExtraWaterData>()` is null or has no `unk18`**. The log showed 12 live pieces without one. We took `unk18` as the bhkPlaceableWater* from the open-source "Water Collision Crash Fix NG" (WaterStore hook).

## What we tried, in order
| Plugin | Method | Result |
| --- | --- | --- |
| 0.41–0.44 | One piece per merged water box covering the lake | Never or rarely in water |
| 0.45 | `ProcessInWater` called each frame | Ignored |
| 0.46 | Cell `waterHeight` follows the surface under him | Ignored |
| 0.47 | Lake pieces again, 4 created per frame, nearest first | Mostly works; falls on freshly made pieces |
| 0.48 | Two 16×16×16 pieces follow him, overlapping hand-over (new one on, old one off 6 frames later) | One lost frame at every hand-over (point 5) |
| 0.49 | 5×5 grid of 8×8 pieces on the block grid; only the far row moves, never the piece he is in | Much better; 1–3 lost frames per 5 s, all at joins (point 4) |
| 0.50 | 16×16 pieces, a second layer shifted by half a piece, plus a one-frame carry-over of his vertical motion | Same rate of lost frames; the carry-over does not hide the drop |
| 0.51 | Vanilla Water1024 row against our row | Both lose a frame at each join |
| 0.52 | One piece that glides after him via `TranslateTo` | Swims about one piece-width, then walks in visible water |
| 0.53 | The glide, plus moving the multibound AABB centre | Same as 0.52 |
| 0.54 | Exit hook calling `RefreshOverlaps` | Crash at the first join |
| 0.55 | Exit hook calling `NotifyCollidableEntered` for the player, inside `__try` | Never triggered: no `ExtraWaterData` on most pieces |

## Questions for a second opinion
1. **Where is the engine's per-reference water collision object** (bhkPlaceableWater or equivalent) for a placed-water activator, if not in `ExtraWaterData::unk18`? Does it only exist for some references, or does it appear later after load?
2. **What exactly sets and clears `relevantWaterHeight` and the actor's in-water state** each frame? Is it the phantom enter/exit callbacks, a per-frame query against `TESWaterSystem` multibounds, or both? Why does leaving one piece clear the state when the actor is still inside another piece of the same water type and height?
3. **Is there a supported way to move placed water's swim volume** without Disable/Enable, the way Nchardak's movable water does? For example `bhkPlaceableWater::Update`, the phantom's `SetPosition`, or the collision object's sync flags.
4. **Can one frame of lost water be prevented on the actor side?** For example by hooking the step that clears the in-water flag, or by keeping `relevantWaterHeight` for one frame when our own data says he is still in water.
5. **Alternative designs:**
   - One huge stationary swim box (256×256 blocks) that only moves when the water height changes, with visual-only water planes elsewhere. Unknown whether Skyrim draws water that has no collision, or swims in water that has no plane.
   - A custom WATR record that is invisible.

## After the second opinion (claude.ai, November 19)
- Its fix 3 (cell water present at load, height changed at runtime) was already our 0.46: the importer gave RP2_MinecraftSpace the has-water flag and DefaultIntWaterWaistHeightStill; Skyrim ignored the runtime height.
- Its key point holds: on a visit the player plays from Minecraft's window, so Skyrim's water needs only a swim volume.
- 0.56 builds its fixes 1 (skip the engine's exit while our records say he is in another piece) and 2 (move the piece's own Havok phantom with hkpShapePhantom::SetPosition under bhkWorld::worldLock).
