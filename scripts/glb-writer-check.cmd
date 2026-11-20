@echo off
rem Offline check of the Skyrim plugin's appearance-file writer (step 5d-6a): builds scripts\glb-writer-check with the
rem plugin's own libraries (build the plugin once first), writes a test .glb, then validates and draws it.
rem Usage: scripts\glb-writer-check.cmd <out folder>
setlocal
set OUT=%~1
if "%OUT%"=="" set OUT=%TEMP%\rp2-glb-writer-check
if not exist "%OUT%" mkdir "%OUT%"
set VCPKG=%~dp0..\adapters\skyrim\build\release\vcpkg_installed\x64-windows-static-md
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cl /nologo /std:c++latest /EHsc /O2 /MD /DNOMINMAX /DWIN32_LEAN_AND_MEAN /I"%VCPKG%\include" /Fo"%OUT%\\" /Fe"%OUT%\GlbWriterCheck.exe" "%~dp0glb-writer-check\GlbWriterCheck.cpp" "%~dp0..\adapters\skyrim\src\GlbWriter.cpp" /link /LIBPATH:"%VCPKG%\lib" DirectXTex.lib ole32.lib >"%OUT%\build.log" || (type "%OUT%\build.log" & exit /b 1)
"%OUT%\GlbWriterCheck.exe" "%OUT%\check.glb" || exit /b 1
call "%~dp0gltf-check.cmd" "%OUT%\check.glb" "%OUT%\check.png" Top 45
