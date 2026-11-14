# scripts

Helper scripts for testing.

- `measure.cmd` (runs `measure-games.ps1`): Phase 1b measurement. Records Skyrim's and Minecraft's RAM, CPU, and GPU use for 60 seconds and appends a summary to `docs/measurements/phase1b.csv`. It waits 10 seconds first so you can click back into the game, and beeps at the start and end. Read-only.
