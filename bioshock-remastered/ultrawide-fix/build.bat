@echo off
rem Builds dinput8.dll into out\Build\Final. Needs Visual Studio or its Build
rem Tools, with the "Desktop development with C++" workload.
setlocal
cd /d "%~dp0"
set "VS="
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS echo Visual C++ build tools not found.& exit /b 1
call "%VS%\VC\Auxiliary\Build\vcvarsall.bat" x86 || exit /b 1
if not exist obj mkdir obj
if not exist out\Build\Final mkdir out\Build\Final
cl /nologo /O2 /MT /W4 /LD src\dinput8.cpp /Fo:obj\ /Fe:out\Build\Final\dinput8.dll /link /DEF:src\dinput8.def /IMPLIB:obj\dinput8.lib || exit /b 1
