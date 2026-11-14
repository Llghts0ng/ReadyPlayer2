@echo off
rem Builds the Ready Player-2 SKSE plugin (build\release\ReadyPlayer2.dll).
rem Needs: Visual Studio 2022 Build Tools (C++), and vcpkg in Tools\vcpkg (see docs\setup.md).
rem The first build downloads and compiles the dependencies, which takes a while.
cd /d "%~dp0"
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cmake --preset release || exit /b 1
cmake --build --preset release || exit /b 1
echo Built build\release\ReadyPlayer2.dll
