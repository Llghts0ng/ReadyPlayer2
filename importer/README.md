# importer

Sampling tools that read files from the player's own Skyrim and Minecraft installs and convert them into the private cache (master design 4.10).

- `ReadyPlayer2.Importer/` is a .NET 10 program built on Mutagen (GPL-3.0). It reads every shout through the load order (shout, words, spells, effects, conditions, projectiles, sound descriptors, and the spoken voice lines for all 10 player voices), extracts the sound files from the game archives, and converts them to mono Ogg with FFmpeg. It writes:
  - `cache/skyrim/shouts/*.json`: one file of game data per shout;
  - `cache/skyrim/shout_settings.json`: the game settings that control shouts;
  - `cache/skyrim/character.json`: the player's character from their newest save's header (name, race, sex) and the race's voice type;
  - `cache/minecraft/resourcepack/`: a resource pack with the sounds, which the Minecraft mod loads automatically.
- `run-importer.cmd` runs it. Copy `game-paths.example.json` to `game-paths.local.json` first.
