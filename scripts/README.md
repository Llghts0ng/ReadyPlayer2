# scripts

Helper scripts for testing.

- `measure.cmd` (runs `measure-games.ps1`): Phase 1b measurement. Records Skyrim's and Minecraft's RAM, CPU, and GPU use for 60 seconds and appends a summary to `docs/measurements/phase1b.csv`. It waits 10 seconds first so you can click back into the game, and beeps at the start and end. Read-only.
- `start-skyrim-test.cmd`: copies the newest built plugin into the Skyrim 1.6.1170 test copy (`C:\Games\Skyrim RP2`), then starts it through SKSE. Steam must be running.
- `install-skyrim-plugin.cmd`: only copies the built plugin into the test copy (close Skyrim first); the start script already does this.
- `start-hub.cmd`: starts the hub (the bridge between the games). Leave its window open while testing; type `help` in it for test commands.
- `gltf-check.cmd` (project in `gltf-check\`): checks an avatar .glb without any game: validates it, lists its bones and size, and draws front and side views into a PNG, optionally with bones turned (`scripts\gltf-check.cmd <file.glb> <out.png> [bone degrees]...`).
- `pose-check.ps1` (source in `pose-check\`): checks Minecraft's pose sender maths against the importer's `steve.glb` using Minecraft's own classes from the launcher install, without starting the game. Must print 0 differences.
- `make-desktop-shortcuts.ps1`: puts numbered Desktop shortcuts to the hub, the Minecraft test client, and the Skyrim test copy. Moves nothing; run it again if the repository moves.
- `collect-logs.ps1`: the last test session's logs, short: the Skyrim plugin's log and only Ready Player-2's lines from the Minecraft test client, with runs of similar lines folded (`-Game skyrim|minecraft|both`, `-MaxLines 300`). Claude Code reads logs with this after the owner tests.
- `check-all.ps1`: builds every part and runs every automatic check (importer self-checks, both avatar files valid, pose-check, Minecraft mod, Skyrim plugin), PASS or FAIL per item. `-GameTest` also runs the automated Minecraft client game test, which opens a Minecraft window for about a minute and saves screenshots to `adapters\minecraft\build\run\clientGameTest\screenshots` (source: `adapters\minecraft\src\gametest`). Refuses to run while a test game is open.
