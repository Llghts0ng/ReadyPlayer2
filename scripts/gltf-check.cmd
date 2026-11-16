@echo off
rem Checks an avatar .glb without any game: validates it, lists its bones and size, and draws front and side views.
rem Usage: scripts\gltf-check.cmd <file.glb> <out.png> [<bone name> <degrees>]...
rem Example: scripts\gltf-check.cmd cache\minecraft\avatar\steve.glb %TEMP%\steve.png right_arm -100 head 25
dotnet run --project "%~dp0gltf-check" -c Release -- %*
