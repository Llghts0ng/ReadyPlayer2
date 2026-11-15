@echo off
rem Copies the built Ready Player-2 plugin into the Skyrim test copy. Close Skyrim first.
rem Build it with adapters\skyrim\build.cmd.
copy /y "%~dp0..\adapters\skyrim\build\release\ReadyPlayer2.dll" "C:\Games\Skyrim RP2\Data\SKSE\Plugins\ReadyPlayer2.dll"
if errorlevel 1 (
  echo Could not copy the plugin. Is Skyrim still running? Close it and try again.
) else (
  echo Plugin installed in the Skyrim test copy.
)
pause
