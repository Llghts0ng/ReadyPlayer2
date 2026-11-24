# Developer setup (Windows)

Everything a new contributor needs to build every part and run the tests on their own PC. Read `CLAUDE.md` first (how
the project is run, and the rules for AI assistants), then this file, then `docs/PROGRESS.md` and `docs/dev-notes.md`.

Rules that matter from the first minute:
- **Never commit or share game files.** Everything taken from Skyrim or Minecraft is sampled at runtime from your own
  installs into `cache/`, which Git ignores (master design 4.10). Do not send your `cache/` folder to anyone.
- **Leave your normal game installs as they are.** Tests run in separate copies: a Skyrim test copy, and Minecraft's
  test client.

## 1. Tools to install

1. **Git for Windows** (git-scm.com). Clone with submodules:
   `git clone --recursive https://github.com/Llghts0ng/ReadyPlayer2.git`
   (in an existing clone: `git submodule update --init`). The Skyrim adapter needs the CommonLibSSE-NG submodule.
2. **Java Development Kit 25**, portable, in `Tools\jdk-25.0.5+8\`: download "Eclipse Temurin 25, Windows x64, JDK,
   .zip" from adoptium.net and unzip it there (any 25 build works; scripts take the first `Tools\jdk-*` folder). Nothing
   is installed system-wide. `Tools\` is ignored by Git.
3. **.NET 10 SDK** (importer, hub, checks): `winget install Microsoft.DotNet.SDK.10`.
4. **Visual Studio 2022 Build Tools** with the "Desktop development with C++" workload (Skyrim plugin).
5. **vcpkg** in `Tools\vcpkg`: `git clone https://github.com/microsoft/vcpkg Tools\vcpkg`, then
   `Tools\vcpkg\bootstrap-vcpkg.bat`. The Skyrim build downloads its libraries through it.
6. **FFmpeg** on your PATH (the importer converts game audio), for example the gyan.dev Windows build.
7. **Your own copies** of Skyrim Special Edition (Steam) and Minecraft Java Edition (the official launcher; start
   it once so `%APPDATA%\.minecraft\versions` has a game file).
8. Internet access on the first builds (Gradle, NuGet and vcpkg download Minecraft, Fabric, Mutagen and libraries).

## 2. The Skyrim test copy (Skyrim 1.6.1170 with SKSE)

The plugin targets Skyrim 1.6.1170 (master design 7.4: the version both multiplayer layers support). Your Steam
install stays as it is; the test copy lives at **`C:\Games\Skyrim RP2`** (scripts expect this path).

1. Copy your whole Steam `Skyrim Special Edition` folder to `C:\Games\Skyrim RP2`.
2. Downgrade the copy with Bethesda's own files: in Steam, open the console (`steam://open/console` in a browser or
   the Run box) and download the three depots below, then copy the downloaded files over the test copy (46 files):
   ```
   download_depot 489830 489831 8442952117333549665
   download_depot 489830 489832 8042843504692938467
   download_depot 489830 489833 1914580699073641964
   ```
3. Add `steam_appid.txt` containing `489830` to the test copy's folder.
4. **SKSE 2.2.6** (skse.silverlock.org, `skse64_2_02_06.7z`): copy `skse64_loader.exe` and `skse64_1_6_1170.dll` into
   the test copy.
5. **Address Library for SKSE Plugins**, "All in One" version 13 (Nexus Mods 32444): copy the two
   `versionlib-1-6-1170-0*.bin` files into `Data\SKSE\Plugins`.
6. In `Documents\My Games\Skyrim Special Edition\SkyrimPrefs.ini`, under `[General]`, add `bAlwaysActive=1` (keeps
   Skyrim running when its window is in the background). Back the file up first.
7. If 1.6.1170 quits silently at start, rename `%LOCALAPPDATA%\Skyrim Special Edition\ContentCatalog.txt` (written by
   newer Skyrim); keep a backup.

Every file the project added to the owner's test copy, with its source, is in `docs/skyrim-installed-files.md`.

## 3. Sample your games (the importer)

1. Copy `importer/game-paths.example.json` to `importer/game-paths.local.json` (ignored by Git: it contains your
   Windows user name) and fill in your paths.
2. Run `importer\run-importer.cmd`. It reads your games (never changes them) and writes into `cache/`: shout data and
   sounds, the Dragonborn's body (`cache\skyrim\avatar\dragonborn.glb`), Steve (`cache\minecraft\avatar\steve.glb`), the
   Minecraft blocks for Skyrim, and `Data\ReadyPlayer2.esl` in the test copy (also added to Skyrim's `Plugins.txt`).
   `--only body` or `--only steve` runs one part.

## 4. Build everything and run the checks

From PowerShell in the repository folder:
```
scripts\check-all.ps1 -GameTest
```
It builds the importer, the Minecraft mod and the Skyrim plugin, runs every self-check, and runs an automated Minecraft
game test that saves screenshots (about a minute; a Minecraft window opens). Every line must say PASS. How to build each
part alone, and every pitfall found so far, is in `docs/dev-notes.md`.

## 5. Play a test

1. `scripts\make-desktop-shortcuts.ps1` once: Desktop shortcuts **Ready Player-2** (the launcher, which runs the hub),
   **RP2 2 - Minecraft test**, **RP2 3 - Skyrim test** and **RP2 3T - Skyrim Together test** (re-run it if the folder moves).
2. Open **Ready Player-2** and press Play: it starts the home game picked in Settings (Steam must be signed in for
   Skyrim; the newest built plugin is installed first). Start the other game from its card on the games screen, or with
   its RP2 shortcut.
3. Nothing to press: Minecraft no longer pauses when its window is not in front while Skyrim is connected (the mod does it).
4. Test keys and commands: `docs/test-keys.md`. Logs after a test: `scripts\collect-logs.ps1`.

The Minecraft test client is separate from your normal `.minecraft` (worlds and settings in `adapters\minecraft\run\`)
and plays offline under a test name.
