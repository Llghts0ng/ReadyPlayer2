# hub

The launcher app: game library scan, avatar picker, sessions, item ledger, and the asset importer (master design 4.1).

**Now (version 0.1):** `ReadyPlayer2.Hub` is only the bridge (master design section 12, step 3): a small .NET console
program that the game adapters on this PC connect to over a local WebSocket, and that passes their messages between
them ([protocol/bridge.md](../protocol/bridge.md)). Start it with `scripts/start-hub.cmd`; type `help` in its window
for test commands. Its log is `%LOCALAPPDATA%\ReadyPlayer2\hub.log`. It uses only ASP.NET Core, which comes with .NET.
