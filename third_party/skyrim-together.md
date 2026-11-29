# Skyrim Together Reborn (installed in the Skyrim test copy; shipped in the player package since L6a)

- What: the Skyrim multiplayer layer chosen to try first (owner, November 23, 2026; master design 7.1,
  `docs/research/skyrim-multiplayer-layer.md`). Codename TiltedEvolution: https://github.com/tiltedphoques/TiltedEvolution
- File: "Skyrim Together Reborn for 1.6.1170", version 1.8.4 (Nexus Mods, mod 69993, October 22, 2026), downloaded by the
  owner; for Skyrim 1.6.1170 or 1.6.1179 with SKSE 2.2.6. Needs Address Library (already in the test copy).
- Licence: GPLv3 or later (its launcher part LGPLv2). Nothing from it is committed to this repository. The player
  package (launcher L6a, `scripts\build-package.ps1`) ships every file on the list below, taken from the test copy (so
  with our launcher and menu builds), with its licence and a link to our patch (`hub/installer/CREDITS.txt`).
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

## Our build with `--connect` (launcher L3b, November 25, 2026; DECIDED by the owner, A1)

- Why: Skyrim Together has no way to connect without its menu (its source, launcher plan "L3 plan"). Our change adds two
  start options to `SkyrimTogether.exe`: `--connect <ip[:port]>` (port 10578 if left out) and `--password <text>`. Once a
  save is loaded (a cell, no loading screen) and steady for 3 seconds, it connects as its menu's Connect button would;
  a failed attempt is retried every 10 seconds, at most 6 times; after the first success it never reconnects by itself.
  Its log says "Will connect to ... (--connect)" and "Connecting to ... (attempt N)".
- The change: `third_party/skyrim-together-connect.patch` (our code, GPLv3 or later like Skyrim Together; two files in
  `Code/client/Services`). To be offered to the project as a pull request against its `dev` branch (owner's call when).
- Build (Claude Code): source tag `v1.8.4` (= its master, the version installed) cloned to `Tools\TiltedEvolution`
  (ignored by Git), the patch applied, portable xmake 3.1.2 in `Tools\xmake-3.1.2` (official zip, checksum checked). From
  PowerShell, with the variable `NoDefaultCurrentDirectoryInExePath` removed (it breaks DirectXTK's shader step):
  `xmake f -p windows -a x64 -m releasedbg --skyrim_version=1.6.1170 -y`, then `xmake build -y SkyrimImmersiveLauncher`.
  Output: `build\windows\x64\releasedbg\SkyrimTogether.exe`. The first configure downloads and builds its libraries
  (long; protobuf failed once by chance, a retry passed).
- Installed in the test copy: `Data\SkyrimTogetherReborn\SkyrimTogether.exe` replaced by our build; the original is kept
  as `SkyrimTogether.exe.nexus-1.8.4` (SHA-256 starts 4af87465). To undo: copy it back. The server is unchanged: both
  builds report `v1.8.4`, which is what the server checks, so players with the original build can still join.

## Its menu hides Connect while the launcher connects (launcher L3d, November 25, 2026)

- The launcher plan says the games' own multiplayer menus are hidden (DECIDED, owner, November 23). Added to the same
  patch: when started with `--connect`, the client tells its menu `setConnectionManaged(true)`, and the menu hides
  Connect, Disconnect and "Connection in progress" (Player manager, Reveal players, Settings and chat stay). If the
  automatic connect gives up (6 attempts), or a connection made by it ends, the client sends `false` and Connect comes
  back, so the player is never stuck. Without `--connect` (the RP2 3T test shortcut) the menu is unchanged.
- The menu is a web page built from `Code/skyrim_ui` (Angular 16). Build (Claude Code): portable Node.js 20.20.2 in
  `Tools\node-v20.20.2-win-x64` (official zip from nodejs.org, SHA-256 checked; upstream builds with Node 20 "iron") with
  pnpm 9.15.9 installed into it; with that folder first on PATH: `pnpm install --frozen-lockfile`, then
  `pnpm deploy:production` in `Code/skyrim_ui`. Output: `Code/skyrim_ui/dist/UI` (the same file list as the installed one).
- Installed in the test copy: `Data\SkyrimTogetherReborn\UI` replaced by our build (original kept as `UI.nexus-1.8.4`),
  and `SkyrimTogether.exe` rebuilt (the original is still `SkyrimTogether.exe.nexus-1.8.4`). To undo: copy both back.

## Visitors go to the host (launcher L4b-4, November 28, 2026)

- Added to the same patch: `--go-to-leader` (with `--connect`) makes the client send its menu's "teleport to player"
  request (`TeleportRequest`) for the party leader once, when it joins the party after the automatic connect
  (`PartyService::OnPartyJoined`). The launcher passes it only for Steve's hidden visitor character joining someone's
  session, so Steve appears next to the host. UNVERIFIED: that the host is the party leader (the server's
  `bAutoPartyJoin` joins players to the only party there is; if the host has no party yet, nothing happens).
- Rebuilt (`xmake build -y SkyrimImmersiveLauncher`, 53 s) and installed in the test copy (November 28, 17:04).

## Community Shaders under Skyrim Together (CSVO, November 28, 2026)

- Symptom: started through Skyrim Together (with or without Mod Organizer), CSVO's Community Shaders 1.8.4 stopped with
  "REL/Module.h(300): Failed to obtain module handle for: SkyrimSE.exe". Plain SKSE was fine.
- Cause: Skyrim Together runs the game inside `SkyrimTogether.exe` and answers `GetModuleHandle("SkyrimSE.exe")` with
  hooks (`immersive_launcher/stubs/FileMapping.cpp`), but hooked kernel32's entry points. Community Shaders imports those
  functions from the API set `api-ms-win-core-libraryloader-l1-2-0.dll`, which leads straight to KernelBase.dll, so its
  call never met the hook. (Checked with dumpbin: our plugin imports from KERNEL32 and got Skyrim's address there.)
- Fix, in the same patch: the `GetModuleHandleW`/`A` hooks sit in KernelBase.dll (where kernel32's lead too), plus
  `GetModuleHandleExW`/`A` (case-insensitive). Checked by Claude: Community Shaders loaded under our build in the test
  copy (its files added for the check and removed after). Worth offering to the Skyrim Together project.
