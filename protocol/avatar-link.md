# Avatar link, version 0.1

How a character from one game appears and moves in another. One method for every character and every 3D game,
so adding a game never means writing code for each pair of games or each item.

Status: the method is DECIDED (owner, November 16, 2026; master design 4.4 item 1b). Formats and field details are
PROPOSED until the first two directions run on them (step 5d-3 for the Dragonborn, then Steve).

## 1. The method

Every 3D game draws a character the same way: a **skeleton** (a tree of bones), **meshes** attached to the bones, and
**textures** on the meshes; each frame it moves the bones. So every character travels as three things:

| What | Content | Size | How often |
| --- | --- | --- | --- |
| **Appearance file** | glTF 2.0 binary (`.glb`): skeleton, skinned meshes, textures, material flags (section 4) | megabytes | built once, cached; rebuilt only when the look changes |
| **Appearance description** | Short JSON naming the body and every worn or held item by the home game's own IDs, plus a few numbers (section 5) | under 2 KB | when the look changes |
| **Pose stream** | Each bone's position and turn, plus morph weights (section 6) | about 2 KB a frame | every frame |

**Where the appearance file comes from (two sources, one format):**
- **Your own avatar:** your home game is always running in the background (principle 17), so **it exports the meshes
  itself** whenever the look changes. The result is exactly the home game's own model (modded items too) with no
  sampling work. Then only the pose stream flows.
- **Everyone else's avatar:** your PC does not run their home game, and game files are never sent between players
  (4.10, principle 18). Your own install builds the file from their appearance description: each game's **sampler**
  turns item IDs into meshes the way the game itself does (for Skyrim: armour record, armour addon for the race and sex,
  mesh, textures). No per-item lists: every vanilla and modded item works, given the session's matching data packages
  (4.9 item 9). Things that are not in game files travel as numbers (body weight, face sliders, dye colours) or, when
  the player made them, as data (a custom Minecraft skin).
- The two sources check each other: the sampler's build of your own avatar must match your home game's export.

**Drawing:** each visited game has **one drawer** that draws any appearance file posed by any pose stream. It never
needs to know which game the character came from.

Rejected as the general method: streaming finished triangles every frame (how Steve reached Skyrim in steps 5b to 5e,
adapted from SkyCraft). It is exact and simple between two games on one PC, but it is about 1,000 times the data, cannot
cross the internet to other players, and would send one game's models to players who must sample their own.

## 2. What each game provides

Three character pieces per game, each written once and working with every other game:

| Piece | Role | Job | First one built |
| --- | --- | --- | --- |
| **Exporter** | home | Writes the live character's appearance file and description when the look changes | Minecraft (Steve), built in 5d-5b (`SteveExporter.java`; description still to come); Skyrim (the Dragonborn), built in 5d-6a (`DragonbornExporter.cpp`) |
| **Pose sender** | home | Reads the live skeleton every frame and sends it in this format | Skyrim (5a read; 5d-3 sends) |
| **Sampler** | viewer | Builds appearance files from a description, from the viewer's own install (importer) | Skyrim (5d-1) |
| **Drawer** | visited | Draws any appearance file with any pose stream | Minecraft (5d-2) |

Plus the parts that let a visitor move in the world, already listed as game criteria 8 to 13 (master design 11.4):
collision export, outside collision, injected input, overlay, hiding the HUD, a puppet player. Their shared vocabulary
is in section 8.

## 3. Space and units

- Appearance files and pose streams use glTF's convention: **Y up, metres, front +Z**, right-handed.
  **1 metre = 1 Minecraft block = 70 Skyrim units** (the scale every game is measured against).
- Each game's world manifest (to come, `protocol/world-manifest.md`) states its own scale and axes, so the sender and the
  drawer convert at the edge. Skyrim: 70 units per metre, Z up; Skyrim (x, y, z) becomes glTF (-x, z, y).
- A character's bones are given in the character's **model space**: relative to the point between its feet, facing +Z.
  Where the character stands and which way it faces in the world is the visited world's business (its movement rules
  and puppet), not the pose stream's.

## 4. Appearance file

A glTF 2.0 binary file (`.glb`), checked with a glTF validator in tests.

1. **One skeleton per character**, one glTF skin. Joint names are the home game's own bone names (Skyrim
   `NPC L Forearm [LLar]`, Minecraft model part paths such as `body/right_arm`). Drawers match the pose stream's bones
   to joints by these names (section 6), so a sender may send more bones than the file uses.
2. **Bind pose = the skeleton's rest pose.** Each joint has one inverse bind matrix, the inverse of its rest matrix in
   model space; meshes bound in another pose are moved into the rest pose when the file is built (Skyrim's hair and
   eyes are, see `importer/ReadyPlayer2.Importer/BodySampler.cs`). A live exporter may instead bind in the pose of the
   moment it exports (PROPOSED, 5d-6a: Skyrim does, since it has no rest pose at hand while running): joint node
   transforms and inverse bind matrices then both describe that pose, which a drawer handles the same way.
3. **Up to 4 bone weights per vertex** (`JOINTS_0`, `WEIGHTS_0`), summing to 1. Rigid parts (Steve's boxes, a held sword)
   are weight 1 on one bone.
4. **Items are parts.** Each worn or held item is its own `.glb` part file, skinned to the same skeleton, and cached by
   its key (section 5). The drawer draws the body and every part with the same pose. Held items are rigid on the hand
   bone (or the game's item bone).
5. **Materials:** a base colour texture (PNG), and the shared flags in the material's `extras.rp2` (section 7).
6. **Morph targets** (glTF) for shapes that bones do not move, for example faces; the pose stream carries their weights.
7. The asset's `extras.rp2` records `{"game": "skyrim", "skeleton": "<skeleton key>", "built_by": "sampler|exporter"}`.

## 5. Appearance description

JSON, sent to the hub and on to other players; small, and made only of IDs and numbers.

```json
{
  "avatar": "dragonborn-1",
  "game": "skyrim",
  "revision": 7,
  "skeleton": "skyrim:Meshes/Actors/Character/Character Assets/skeleton.nif",
  "body": { "race": "skyrim:Skyrim.esm:00013746", "sex": "male", "weight": 50 },
  "parts": [
    { "slot": "body", "item": "skyrim:Skyrim.esm:00012E49" },
    { "slot": "hand_right", "item": "skyrim:Skyrim.esm:00012EB7" }
  ],
  "numbers": { "skin_tone": "#c8a088", "hair_colour": "#3b2a1a" },
  "morphs": {},
  "player_data": {}
}
```

- The form IDs above are examples written from memory (Nord race, iron cuirass, iron sword; UNVERIFIED).
- **IDs are the home game's own**, namespaced as in the item ledger (4.9 item 9): `skyrim:<plugin>:<form ID>`,
  `minecraft:diamond_chestplate`. The sampler follows the game's own rules from the ID to the mesh; nobody lists items.
- `revision` goes up whenever the look changes; viewers rebuild only the parts that changed.
- `player_data` carries things the player made, never game files (a custom Minecraft skin image, by hash, sent once).
- **Part cache key:** game, item ID, the body it is fitted to (race and sex, or the skeleton key), and any numbers that
  change its shape. Built parts live in `cache/<game>/parts/`.

## 6. Pose stream

One frame message per character per drawn frame (locally) or at a fixed rate with interpolation (network, later):

| Field | Type | Notes |
| --- | --- | --- |
| `avatar` | u32 | the character, as known on this link |
| `revision` | u32 | the appearance revision this pose belongs to |
| `frame` | u32 | counts up; a drawer keeps the newest |
| `time` | f64 | seconds, the sender's clock |
| `skeletonVersion` | u32 | changes whenever the list of bones changes; the names are sent with it |
| `names` | boneCount x name (UTF-8, at most 63 bytes) | only when `skeletonVersion` changes; drawers map names to joints once |
| `boneCount` | u32 | at most 256 |
| `bones` | boneCount x (translation f32 x 3, rotation quaternion f32 x 4, scale f32) | model space, section 3; 32 bytes a bone |
| `morphCount` | u16 | |
| `morphs` | morphCount x f32 | weights, in the appearance file's morph order |
| `hidden` | bit set, one bit per part | parts not drawn this frame (a sheathed weapon drawn separately, and so on) |

**Joints the pose does not include** (a drawer rule): they follow their nearest ancestor joint that the pose does
include, keeping their rest offset from it; a joint with no such ancestor keeps its rest pose. Never leave a missing
joint at its rest position in model space: the mesh then stretches between moving and still bones (owner's test,
November 16, 2026: Skyrim's live skeleton sent 50 bones, the Dragonborn's body uses 59, and his fingers and feet stayed
behind).

Skyrim's live third-person skeleton has about 50 nodes (about 1.6 KB a frame); network compression comes later (estimate
10 to 20 KB per second per avatar, master design 4.4, UNVERIFIED).

## 7. Shared material flags

`extras.rp2` on a glTF material. Each drawer maps every flag to its game's nearest effect.

| Flag | Values | Example |
| --- | --- | --- |
| `alpha` | `opaque`, `cutout` (with `cutoff`), `blend` | Skyrim hair: cutout; Minecraft glass: blend |
| `double_sided` | true or false | |
| `emissive` | true or false | Minecraft spider eyes |
| `glint` | true or false | Minecraft enchantment shimmer |
| `tint` | `skin`, `hair`, `dye0` ... | colour from the description's numbers |

## 8. Shared vocabularies for moving in another world (PROPOSED)

- **Controls:** move (x, y), look (yaw, pitch), jump, sneak, sprint, attack, use, inventory, menu, hotbar 1 to 9.
  Each game maps its own keys to these (controls follow the character, principle 20).
- **Surfaces** (what the feet touch, for footsteps and similar): grass, dirt, stone, wood, metal, sand, gravel, snow,
  ice, mud, water, cloth, glass. Each game maps its materials to and from this list once (replaces the direct Skyrim to
  Minecraft table in `src/SteveGround.cpp`).
- **Damage:** a share of standard health plus a type (master design 4.12).

## 9. Transport

- **On one PC:** shared memory, one pose slot per direction (newest pose only), in the Minecraft-Skyrim link (`AvatarProto.java`,
  `AvatarLink.cpp`, version 20 (17 adds Minecraft's terrain for the Dragonborn, step 5d-7a: message kinds 20 to 22 in the message ring; 18, step 5d-7b: a slot saying where Skyrim's movement has put the Dragonborn, which Minecraft's player follows; 19, step 5d-7b2: Minecraft's keys and mouse for him; 20, step 5d-7c: the terrain is kept up as he walks, sections resent when a block changes, and message kind 23 drops a section left behind): Skyrim to Minecraft since 5d-3, Minecraft to Skyrim since 5d-5; since 5d-5b the Minecraft slot also carries overlay flags, 1 for the red hurt flash and 2 for the white flash). Appearance files are written
  to the cache folder; the sender announces the file's path and revision in its pose slot.
- **Between players:** through the nexus (later): descriptions and pose frames only, never appearance files.

## 10. Moving to this method

1. **Dragonborn in Minecraft (step 5d-3):** Skyrim's pose sender and Minecraft's drawer speak this format first.
2. **Risk test: can the importer build Steve from the Minecraft install without running the game? PASSED (November 16,
   2026; `importer/minecraft-models/ModelDump.java`, all 358 entity models of Minecraft 26.2 in 0.15 s).** Minecraft's player
   and armour shapes live in its program code, not in files. Plan: a small Java tool loads the player's own Minecraft
   jar and asks Minecraft's own model code for the shapes (UNVERIFIED). Needed for other players' Steves; your own Steve
   comes from the live exporter anyway.
3. **Steve in Skyrim on this method:** Minecraft's exporter (per model part, live) and pose sender; Skyrim's drawer
   skins the appearance file on the CPU and hands the triangles to the drawing code it already has. Streaming of his
   body's triangles was removed in 5d-5c (link version 16), after the owner confirmed the new Steve; only his
   first-person arm and held item are still streamed, until first person moves to this method.
   **Exporter built (5d-5b, PROPOSED details):** it records what Minecraft's own drawing of the player submits. Each model
   (body, each armour piece, cape, shield, a parrot, anything another mod adds) is its own set of bones: the body keeps
   the plain part paths, the others get the model's name in front (`PlayerModel#3:head`, `ShieldModel#1:plate`). Held
   items are rigid on the hand (or head) bone. Dye and tint colours are vertex colours (`COLOR_0`). Large textures (the
   item atlas, the paletted armour-trim atlas, which exists only on the graphics card and is copied back the way
   Minecraft's texture dump does it) are cut to the area the look uses. A new file is written when the look changes and
   stays the same for two frames, at most twice a second: `cache/minecraft/avatar/live/steve-live-<session>-<n>.glb`.
   Checked by the client game test (picture 6 against picture 5) and `scripts\check-all.ps1`.
4. **Skyrim's live exporter (5d-6a, PROPOSED details):** while Minecraft draws the Dragonborn, Skyrim lists the visible
   shapes of the player's third-person 3D twice a second; when the list or a texture changes and holds for one more check,
   it copies each shape from Skyrim's own CPU copy (skin partition vertex buffer; the sculpted face's morphed positions),
   skins it into model space in the current pose, reads the diffuse textures through Skyrim's file loading (mods work),
   and a worker thread decodes them (DirectXTex) and writes
   `%LOCALAPPDATA%/ReadyPlayer2/cache/skyrim/avatar/live/dragonborn-live-<session>-<n>.glb`. The path and revision go
   with every pose (version 22, at the same place as Steve's); Minecraft loads the new file in place of the sampled body.
   Hair colour is a vertex colour; the face's painted tint, skin tint and normal maps come in 5d-6b.
5. Then the description and sampler for worn items (Skyrim armour first), and the surfaces and controls vocabularies.

## 11. Open questions

- The player's own Skyrim face: send the face sliders and rebuild with FaceGen's morph files, or treat the shaped head as
  the player's own creation (OPEN; master design and `docs/research/avatar-rendering.md` 3.1).
- Effects that are not part of a body (spell glows, particles, Minecraft's held-item animations that are not bones):
  later, as their own format.
- Skeletons of non-human characters (a Skyrim werewolf, a Minecraft horse): the method holds (any skeleton), not yet
  tried.
