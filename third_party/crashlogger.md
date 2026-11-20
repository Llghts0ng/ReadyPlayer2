# Crash Logger SSE (installed in the Skyrim test copy; not redistributed)

- What: an SKSE plugin that writes a crash report (the crashing place, call stack with function names, registers and the
  game objects involved) when Skyrim crashes.
- Source: https://github.com/alandtse/CrashLoggerSSE, release v1.27.0 (October 25, 2026), `CrashLogger_1.27.0.7z`.
- License: MIT. Nothing from it is committed to this repository.
- Installed: November 20, 2026, with the owner's permission ("sure you can use the crash logger"), into
  `C:\Games\Skyrim RP2\Data\SKSE\Plugins\`: `CrashLogger.dll`, `CrashLogger.pdb`, `msdia140.dll` (Microsoft's symbol
  reader, shipped with the release). Remove those three files to uninstall.
- Reports: `Documents\My Games\Skyrim Special Edition\SKSE\crash-*.log`. `scripts\start-skyrim-test.cmd` also copies
  `ReadyPlayer2.pdb` next to our plugin so the reports name our functions.
