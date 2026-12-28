@echo off
setlocal
cd /d "%~dp0"
if not exist "..\bin" mkdir "..\bin"
if not exist "..\build" mkdir "..\build"
if not exist "..\bin\.gdignore" type nul > "..\bin\.gdignore"

rem Reuse an x64 developer prompt, otherwise locate Visual Studio or Build Tools.
where cl.exe >nul 2>&1
if not errorlevel 1 if /i "%VSCMD_ARG_TGT_ARCH%"=="x64" goto compile
set "VSROOT="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto missing
for /f "usebackq delims=" %%V in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%V"
if not defined VSROOT goto missing
if not exist "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" goto missing
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1

:compile
cd /d "%~dp0"
cl /nologo /O2 /std:c++17 /MT /utf-8 /EHsc /I"..\..\include" /Fo..\build\ ..\..\src\board.cpp ..\..\src\game.cpp turn.cpp /Fe:..\bin\campaign.exe
if errorlevel 1 exit /b 1
type nul > "..\bin\level-select.ok"
exit /b 0

:missing
echo Install Visual Studio 2022 or later with Desktop development with C++, then rerun this script.
exit /b 1
