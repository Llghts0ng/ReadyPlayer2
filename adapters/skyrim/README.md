# Skyrim adapter

The SKSE plugin that runs inside Skyrim Special Edition (tested target: 1.7.104), built on CommonLibSSE-NG (GPL-3.0-or-later, pinned at 16.5.0 as a Git submodule in `extern/CommonLibSSE-NG`) and Address Library.

- **Build:** double-click `build.cmd`. Needs Visual Studio 2022 Build Tools (C++) and vcpkg in `Tools/vcpkg` (see `docs/setup.md`). Output: `build/release/ReadyPlayer2.dll`. The first build compiles the dependencies and takes several minutes.
- **Install for testing:** copy `ReadyPlayer2.dll` into Skyrim's `Data\SKSE\Plugins` folder; every file added to the game folder is listed in `docs/skyrim-installed-files.md`.
- **Log:** `Documents\My Games\Skyrim Special Edition\SKSE\ReadyPlayer2.log`.
- **Version 0.1 (Phase 1b, step 3a):** proves the plugin loads and logs when Skyrim goes into or out of the background. Background mode itself (sound blocking, frame cap) is step 3b.
- After cloning the repository, run `git submodule update --init adapters/skyrim/extern/CommonLibSSE-NG` once.
- **Version 0.7 (step 3, the bridge):** connects to the local hub (`src/Bridge.cpp`, IXWebSocket); shows bridge messages in the top-left corner, travels when another game asks, and reports every trip.
