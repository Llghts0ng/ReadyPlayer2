# importer

Sampling tools that read files from the player's own Skyrim and Minecraft installs and convert them into the private cache (master design 4.10).

- `ReadyPlayer2.Importer/` is a .NET 10 program built on Mutagen (GPL-3.0). It reads every shout through the load order (shout, words, spells, effects, conditions, projectiles, sound descriptors, and the spoken voice lines for all 10 player voices), extracts the sound files from the game archives, and converts them to mono Ogg with FFmpeg. It writes:
  - `cache/skyrim/shouts/*.json`: one file of game data per shout;
  - `cache/skyrim/shout_settings.json`: the game settings that control shouts;
  - `cache/skyrim/character.json`: the player's character from their newest save's header (name, race, sex) and the race's voice type;
  - `cache/minecraft/resourcepack/`: a resource pack with the sounds, which the Minecraft mod loads automatically.
- `run-importer.cmd` runs it. Copy `game-paths.example.json` to `game-paths.local.json` first.

## The Dragonborn's body (step 5d)

`run-importer.cmd --only body` (or `dotnet run -c Release -- --only body [--weight 0..100]`) samples only the body:
the character's race (from the newest save) gives its naked body meshes, default head parts and skeleton, read from
the load order with Mutagen and NiflySharp. It writes:
- `cache/skyrim/avatar/dragonborn.glb`: one glTF binary file with the skeleton (rest pose), the skinned meshes (moved into
  the skeleton's rest pose, so each bone has one bind matrix) and the diffuse textures as PNG. Axes: Y up, metres
  (1 metre = 70 Skyrim units = 1 Minecraft block), front +Z; Skyrim (x, y, z) becomes (-x, z, y).
- `cache/skyrim/avatar/dragonborn.json`: a summary (bones used, counts per mesh, and a bind self-check per mesh that
  must be 0).

Not yet sampled: worn armour, the player's own face and skin tone, the real body weight (default 50), normal maps.

## Steve and every Minecraft entity model (step 5d-4)

`run-importer.cmd --only steve` builds Minecraft characters from the player's own Minecraft install without starting the
game. Minecraft's models live in its program code, so `minecraft-models/ModelDump.java` is run with the player's
Minecraft game file and its libraries on the class path (built from the version's `.json`, as the launcher does). It asks
Minecraft's own model list (`LayerDefinitions.createRoots`) for every entity model, and the player renderer for its
0.9375 resize. It writes:
- `cache/minecraft/models/entity_models.json`: every entity model's parts, pivots and faces (358 models in 26.2);
- `cache/minecraft/avatar/steve.glb`: the player model as glTF, one bone per model part (named by path, such as
  `right_arm/right_sleeve`), the default Steve skin from the game file, nearest filtering. Axes as the Dragonborn's.

For now the project's portable JDK (`Tools\`) runs the tool from source; for players it becomes a compiled jar run with
the Java that Minecraft's launcher installs.
