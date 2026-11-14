@echo off
rem Starts a test copy of Minecraft with the Ready Player-2 mod loaded.
rem It runs from adapters\minecraft\run\ and never touches your normal .minecraft folder.
rem Uses the portable JDK in Tools\ (not committed to Git; see docs\setup.md).
cd /d "%~dp0"
set "JAVA_HOME=%~dp0..\..\Tools\jdk-25.0.5+8"
call gradlew.bat runClient
pause
