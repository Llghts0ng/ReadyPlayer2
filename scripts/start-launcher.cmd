@echo off
rem Starts the Ready Player-2 launcher, which also runs the hub (hub\ReadyPlayer2.Hub; docs\research\launcher-plan.md, L1).
rem Builds it first when its code changed (a few seconds), then opens its window, and this window closes.
rem The hub's log is %LOCALAPPDATA%\ReadyPlayer2\hub.log; settings are in settings.json beside it.
cd /d "%~dp0..\hub\ReadyPlayer2.Hub"
dotnet build -c Release -v q -nologo
if errorlevel 1 (
  echo The launcher did not build. Send this window's text to Claude Code.
  pause
  exit /b 1
)
start "" "bin\Release\net10.0-windows\ReadyPlayer2.exe"
