# Skyrim Together Reborn (installed in the Skyrim test copy; not redistributed)

- What: the Skyrim multiplayer layer chosen to try first (owner, November 23, 2026; master design 7.1,
  `docs/research/skyrim-multiplayer-layer.md`). Codename TiltedEvolution: https://github.com/tiltedphoques/TiltedEvolution
- File: "Skyrim Together Reborn for 1.6.1170", version 1.8.4 (Nexus Mods, mod 69993, October 22, 2026), downloaded by the
  owner; for Skyrim 1.6.1170 or 1.6.1179 with SKSE 2.2.6. Needs Address Library (already in the test copy).
- Licence: GPLv3 or later (its launcher part LGPLv2). Nothing from it is committed to this repository.
- Installed November 23, 2026, by copying the archive's contents into `C:\Games\Skyrim RP2\Data\` (no file was
  replaced). Every file added is listed in `third_party/skyrim-together-files.txt` (505 files): the plugins
  `SkyrimTogether.esp` and `SkyrimTogetherQuestPatches.esp`, loose scripts in `scripts\` (and their sources in
  `scripts\source\`), `meshes\Interface\logo\`, and the folders `SkyrimTogetherReborn\` (launcher, server, interface) and
  `SkyrimTogetherRebornBehaviors\`. To uninstall, delete the files on that list.
- Plugins: on only for Skyrim Together sessions (`scripts\skyrim-together-plugins.ps1`), because with them on, a Skyrim
  not started by `SkyrimTogether.exe` shows a "Skyrim Together is not running!" box. Backup of the plugin list before the
  first change: `%LOCALAPPDATA%\Skyrim Special Edition\Plugins.txt.rp2-backup-2026-11-23`.
- Starting: Desktop shortcut "RP2 3T - Skyrim Together test" (`scripts\start-skyrim-test.cmd together`): plugins on, the
  local server (`SkyrimTogetherServer.exe`, settings in `SkyrimTogetherReborn\config\STServer.ini`, port 10578), then
  `SkyrimTogether.exe --exePath "C:\Games\Skyrim RP2\SkyrimSE.exe"`, which starts Skyrim in its own process and loads
  SKSE (and so our plugin). "RP2 3" turns the plugins off again.
- In game: Right Ctrl or F2 opens its menu; connect to `127.0.0.1` (port 10578 is the default).
- Server settings left at their defaults for test 1. Known clash to settle later: its own death system
  (`bEnableDeathSystem=true`) against our death rules (master design 4.12).
