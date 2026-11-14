@echo off
rem Phase 1b: measures Skyrim's and Minecraft's RAM, CPU, and GPU use for 60 seconds.
rem Type a short name for what is running when asked, for example: Skyrim alone
cd /d "%~dp0"
set /p LABEL=What is running right now (for example "Skyrim alone")?
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0measure-games.ps1" -Label "%LABEL%"
pause
