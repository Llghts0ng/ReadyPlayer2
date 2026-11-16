@echo off
rem Samples Skyrim shouts (sounds and data) from your own install into the cache\ folder.
rem Reads game-paths.local.json for the Skyrim folder. Never changes the game folder.
rem Needs the .NET 10 SDK and FFmpeg (see docs\setup.md).
cd /d "%~dp0ReadyPlayer2.Importer"
dotnet run -c Release -- %*
pause
