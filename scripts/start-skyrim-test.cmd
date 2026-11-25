@echo off
rem Starts the Skyrim 1.6.1170 test copy through SKSE (master design 7.4).
rem The plugin's log: Documents\My Games\Skyrim Special Edition\SKSE\ReadyPlayer2.log
rem
rem Steam must be running and signed in BEFORE Skyrim starts: otherwise Skyrim starts Steam, Steam restarts Skyrim, and
rem the restarted Skyrim runs without SKSE or the Ready Player-2 plugin (owner's test, November 16, 2026: no test key
rem worked, and the plugin wrote no log). So this script starts Steam itself when needed and waits until it is signed in.

rem With the argument "together" (prototype 3, test 1): Skyrim Together Reborn's plugins on, its local server started,
rem and Skyrim started through SkyrimTogether.exe (which loads SKSE and our plugin). Without it: its plugins off, as
rem before. third_party/skyrim-together.md.
rem The launcher (hub/ReadyPlayer2.Hub) runs this script in a hidden window with RP2_NOPAUSE=1: then it never waits for a key.
rem Launcher L3b: "together <address>" also passes --connect <address> to Skyrim Together (our build connects by itself
rem once the save is loaded; third_party/skyrim-together.md), and "together <address> noserver" (joining someone else's
rem session) does not start a local Skyrim Together server.

rem Windows' own find (Git's Unix find can come first on the path in some shells).
set "FIND=%SystemRoot%\System32\find.exe"
set "STR=C:\Games\Skyrim RP2\Data\SkyrimTogetherReborn"
set "STATE=off"
if /i "%~1"=="together" set "STATE=on"
set "CONNECT="
if not "%~2"=="" set "CONNECT=--connect %~2"
set "SERVER=yes"
if /i "%~3"=="noserver" set "SERVER=no"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0skyrim-together-plugins.ps1" -State %STATE%

rem First copy the newest built plugin into the test copy (Skyrim is not running yet, so the file is free).
set "BUILT=%~dp0..\adapters\skyrim\build\release\ReadyPlayer2.dll"
if exist "%BUILT%" (
  copy /y "%BUILT%" "C:\Games\Skyrim RP2\Data\SKSE\Plugins\ReadyPlayer2.dll" >nul
  if errorlevel 1 (
    echo Could not update the plugin. Is Skyrim already running? Close it and try again.
    if not defined RP2_NOPAUSE pause
    exit /b 1
  )
  rem Its symbols too, so Crash Logger's reports name our own functions (third_party/crashlogger.md).
  if exist "%BUILT:.dll=.pdb%" copy /y "%BUILT:.dll=.pdb%" "C:\Games\Skyrim RP2\Data\SKSE\Plugins\ReadyPlayer2.pdb" >nul
)

call :SteamSignedIn
if not errorlevel 1 goto :steamReady
echo Starting Steam first, then Skyrim. Sign in to Steam if it asks.
for /f "tokens=2*" %%a in ('reg query "HKCU\Software\Valve\Steam" /v SteamExe 2^>nul ^| "%FIND%" "SteamExe"') do set "STEAMEXE=%%b"
if not defined STEAMEXE (
  echo Steam was not found. Start Steam yourself, then run this again.
  if not defined RP2_NOPAUSE pause
  exit /b 1
)
start "" "%STEAMEXE%" -silent
for /l %%i in (1,1,90) do (
  call :SteamSignedIn
  if not errorlevel 1 goto :steamReady
  timeout /t 2 /nobreak >nul
)
echo Steam did not finish signing in within 3 minutes. Start Steam yourself, then run this again.
if not defined RP2_NOPAUSE pause
exit /b 1

:steamReady
rem A few more seconds so Steam is fully up before Skyrim asks it.
timeout /t 5 /nobreak >nul
if "%STATE%"=="on" goto :together
start "" /D "C:\Games\Skyrim RP2" "C:\Games\Skyrim RP2\skse64_loader.exe"
exit /b 0

:together
if "%SERVER%"=="no" goto :togetherClient
tasklist /FI "IMAGENAME eq SkyrimTogetherServer.exe" 2>nul | "%FIND%" /I "SkyrimTogetherServer.exe" >nul || (
  start "Skyrim Together server" /D "%STR%" "%STR%\SkyrimTogetherServer.exe"
  timeout /t 3 /nobreak >nul
)
:togetherClient
if defined CONNECT echo Skyrim Together connects to %~2 once the save is loaded.
start "" /D "%STR%" "%STR%\SkyrimTogether.exe" --exePath "C:\Games\Skyrim RP2\SkyrimSE.exe" %CONNECT%
exit /b 0

rem Succeeds (errorlevel 0) when steam.exe runs and a user is signed in (ActiveUser is not 0).
:SteamSignedIn
tasklist /FI "IMAGENAME eq steam.exe" 2>nul | "%FIND%" /I "steam.exe" >nul || exit /b 1
reg query "HKCU\Software\Valve\Steam\ActiveProcess" /v ActiveUser 2>nul | "%FIND%" "ActiveUser" | "%FIND%" /V "0x0" >nul || exit /b 1
exit /b 0
