@echo off
setlocal
cd /d "%~dp0"
if defined VSCMD_VER goto ready
for /f "tokens=*" %%i in ('"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath') do set "VSROOT=%%i"
if not defined VSROOT set "VSROOT=%ProgramFiles(x86)%\Microsoft Visual Studio\2019\BuildTools"
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
:ready
if not exist build mkdir build
if not exist dist mkdir dist
rc /nologo /fo build\pet.res src\pet.rc || exit /b 1
cl /nologo /std:c++17 /permissive- /W4 /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX /O1 /Gy /MT /EHsc /Fobuild\main.obj src\main.cpp build\pet.res /link /MANIFEST:NO /SUBSYSTEM:WINDOWS /OPT:REF /OPT:ICF /OUT:dist\TailCursor.exe || exit /b 1
