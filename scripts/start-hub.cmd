@echo off
rem Starts the Ready Player-2 hub (the bridge between the games; protocol\bridge.md).
rem Leave this window open while testing. Type "help" in it for test commands, "quit" to stop.
rem The log is %LOCALAPPDATA%\ReadyPlayer2\hub.log
title Ready Player-2 hub
cd /d "%~dp0..\hub\ReadyPlayer2.Hub"
dotnet run -c Release
pause
