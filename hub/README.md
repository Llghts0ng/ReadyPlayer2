# hub

The launcher app: game library scan, avatar picker, sessions, item ledger, and the asset importer (master design 4.1).
Plan and steps: [docs/research/launcher-plan.md](../docs/research/launcher-plan.md).

**Now (version 0.3, launcher step L1):** `ReadyPlayer2.Hub` builds `ReadyPlayer2.exe`, the launcher window (Avalonia UI,
in an 8-bit arcade style) with the hub inside it. The hub is the bridge that the game adapters on this PC connect to over a
local WebSocket, and that passes their messages between them ([protocol/bridge.md](../protocol/bridge.md)); it runs while
the window is open. Start it with the **Ready Player-2** Desktop shortcut or `scripts/start-launcher.cmd` (builds first).

- Main screen: Play, Settings, Quit. Play starts the home game picked in Settings (a development stand-in until the
  character screen, step L2), and shows the games screen.
- Games screen: each game's state (offline, starting with a clock, ready or connected, did not start), a Start button per
  game (a test tool while trips still need both games running), the hub's log, and a box for the hub's test commands
  (type `help`).
- Time from Start to "loaded and connected to the hub" is added to `docs/measurements/launch-times.csv`.
- Files in `%LOCALAPPDATA%\ReadyPlayer2\`: `hub.log`, `settings.json`, `minecraft-start.log` (Gradle's and the test
  client's output when the launcher starts Minecraft).
- `ReadyPlayer2.exe --show settings` or `--show play` opens on that screen without starting a game (for screenshot checks).

Code: `Bridge.cs` (the hub), `GameWindows.cs` (bringing a game to the front on trips), `Games.cs` (starting games and
following their state), `Settings.cs`, `MainWindow.axaml` and `App.axaml` (the screens and the arcade style), `Arcade.cs`
(the drawn starfield and portal sprite). Libraries and font: `third_party/launcher.md`.
