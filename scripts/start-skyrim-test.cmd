@echo off
rem Starts the Skyrim 1.6.1170 test copy through SKSE (master design 7.4). Steam must be running.
rem The plugin's log: Documents\My Games\Skyrim Special Edition\SKSE\ReadyPlayer2.log
rem First copies the newest built plugin into the test copy (Skyrim is not running yet, so the file is free).
set "BUILT=%~dp0..\adapters\skyrim\build\release\ReadyPlayer2.dll"
if exist "%BUILT%" (
  copy /y "%BUILT%" "C:\Games\Skyrim RP2\Data\SKSE\Plugins\ReadyPlayer2.dll" >nul
  if errorlevel 1 (
    echo Could not update the plugin. Is Skyrim already running? Close it and try again.
    pause
    exit /b 1
  )
)
start "" /D "C:\Games\Skyrim RP2" "C:\Games\Skyrim RP2\skse64_loader.exe"
