@echo off
setlocal
chcp 65001 >nul
cd /d "%~dp0"
set "ENGINE=%GODOT_EXE%"
if not exist "%ENGINE%" set "ENGINE="
if exist "%~dp0godot.exe" set "ENGINE=%~dp0godot.exe"
if not exist "%ENGINE%" for %%G in ("%~dp0Godot_v4*-stable_win64.exe") do if exist "%%~fG" set "ENGINE=%%~fG"
if not exist "%ENGINE%" for /f "delims=" %%G in ('where godot.exe 2^>nul') do if not defined ENGINE set "ENGINE=%%G"
if not exist "%ENGINE%" (
  echo 请把 Godot 4 标准版放在当前目录并命名为 godot.exe，或将 GODOT_EXE 设为程序的完整路径。
  pause
  exit /b 1
)
if exist "bin\campaign.exe" if exist "bin\level-select.ok" goto ready
call "engine\rebuild.cmd"
if errorlevel 1 (
  echo 编译失败。请检查是否已安装 Visual Studio 的「使用 C++ 的桌面开发」工作负载。
  pause
  exit /b 1
)
:ready
cd /d "%~dp0"
if /i "%~1"=="editor" (
  start "" "%ENGINE%" --editor --path .
  exit /b 0
)
if /i "%~1"=="--headless" goto headless
start "" "%ENGINE%" --path . %*
exit /b 0

:headless
"%ENGINE%" --path . %*
exit /b %errorlevel%
