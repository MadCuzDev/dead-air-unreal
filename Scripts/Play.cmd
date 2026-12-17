@echo off
rem ---------------------------------------------------------------------------
rem  Dead Air - Station 06 launcher
rem
rem  Starts the standalone game on the generated Station06 map. Safe to run from
rem  any working directory, and needs no quoting when called from a launcher,
rem  task or action:  C:\Users\desktop-dev\Documents\dead-air-unreal\Scripts\Play.cmd
rem
rem  Usage:  Play.cmd [Monster] [Difficulty] [options]
rem          Monster      Listener (default) or Weaver
rem          Difficulty   0 easy, 1 medium (default), 2 hard, 3 nightmare
rem          /join ADDR   connect to a running server instead of hosting,
rem                       for example 127.0.0.1:27606
rem          /editor      open Unreal Editor instead of the standalone game
rem          /wait        run in the foreground until the game exits
rem          /check       report engine, build and map status, launch nothing
rem
rem  Point at a different engine install with the DEADAIR_ENGINE environment
rem  variable when 5.8 is not the one you want.
rem ---------------------------------------------------------------------------
setlocal enabledelayedexpansion

set "ENGINE=%DEADAIR_ENGINE%"
if not defined ENGINE set "ENGINE=%USERPROFILE%\Epic Games\UE_5.8"
if not exist "%ENGINE%\Engine\Binaries\Win64\UnrealEditor.exe" if not defined DEADAIR_ENGINE set "ENGINE=%ProgramFiles%\Epic Games\UE_5.8"

set "EXE=%ENGINE%\Engine\Binaries\Win64\UnrealEditor.exe"
set "PROJ=%~dp0..\DeadAir.uproject"
set "BUILD=%~dp0..\Binaries\Win64\UnrealEditor-DeadAir.dll"
set "MAP=%~dp0..\Content\Maps\Station06.umap"
set "SETUP=%~dp0..\Scripts\Setup.ps1"

set "MONSTER=Listener"
set "DIFFICULTY=1"
set "MODE=menu"
set "JOIN="
set "EDITOR="
set "WAIT="
set "CHECK="

:parse
if "%~1"=="" goto parsed
if /i "%~1"=="/menu" ( set "MODE=menu" & shift & goto parse )
if /i "%~1"=="/join"   ( set "MODE=join" & set "JOIN=%~2" & shift & shift & goto parse )
if /i "%~1"=="/editor" ( set "EDITOR=1"  & shift & goto parse )
if /i "%~1"=="/wait"   ( set "WAIT=1"    & shift & goto parse )
if /i "%~1"=="/check"  ( set "CHECK=1"   & shift & goto parse )
if /i "%~1"=="/?"      goto usage
if "%~1"=="0" ( set "MODE=host" & set "DIFFICULTY=0" & shift & goto parse )
if "%~1"=="1" ( set "MODE=host" & set "DIFFICULTY=1" & shift & goto parse )
if "%~1"=="2" ( set "MODE=host" & set "DIFFICULTY=2" & shift & goto parse )
if "%~1"=="3" ( set "MODE=host" & set "DIFFICULTY=3" & shift & goto parse )
if /i "%~1"=="Listener" ( set "MODE=host" & set "MONSTER=Listener" & shift & goto parse )
if /i "%~1"=="Weaver" ( set "MODE=host" & set "MONSTER=Weaver" & shift & goto parse )
echo Unknown argument: %~1
exit /b 2
:parsed

echo engine : %EXE%
if not exist "%EXE%" (
    echo    ^> not installed. Set DEADAIR_ENGINE to your engine folder and retry.
    exit /b 1
)

echo project: %PROJ%
if not exist "%PROJ%" (
    echo    ^> uproject missing.
    exit /b 1
)

echo build  : %BUILD%
if not exist "%BUILD%" (
    echo    ^> not compiled yet. Run Scripts\Setup.ps1 once first, for example:
    echo      powershell -ExecutionPolicy Bypass -File "%SETUP%" -EngineRoot "%ENGINE%" -NoLaunch
    exit /b 1
)

echo map    : %MAP%
if not exist "%MAP%" (
    echo    ^> Station06 map missing. Same fix: run Scripts\Setup.ps1 once.
    exit /b 1
)

if defined CHECK exit /b 0

tasklist /fi "imagename eq UnrealEditor.exe" 2>nul | find /i "UnrealEditor.exe" >nul
if not errorlevel 1 echo note   : an UnrealEditor.exe is already running; hosting needs port 27606 free

set "URL=/Game/Maps/Station06?listen?Shift=1?Monster=%MONSTER%?Difficulty=%DIFFICULTY%"
if /i "%MODE%"=="join" if defined JOIN set "URL=%JOIN%"
if /i "%MODE%"=="menu" set "URL=/Game/Maps/Station06?Title=1"

if defined EDITOR (
    if defined WAIT (
        "%EXE%" "%PROJ%" -log
        exit /b !errorlevel!
    )
    start "Dead Air - Editor" "%EXE%" "%PROJ%" -log
    exit /b 0
)

echo start  : %URL%
rem Unreal startup diagnostics: search Saved\Logs\DeadAir.log for DeadAir: InitGame and HUD screen.
if defined WAIT (
    "%EXE%" "%PROJ%" "%URL%" -game -window -ResX=1600 -ResY=900 -log
    exit /b !errorlevel!
)
start "Dead Air" "%EXE%" "%PROJ%" "%URL%" -game -window -ResX=1600 -ResY=900 -log
exit /b 0

:usage
echo Usage: Play.cmd [Monster] [Difficulty] [options]
echo        Monster      Listener or Weaver
echo        Difficulty   0 easy, 1 medium, 2 hard, 3 nightmare
echo        /join ADDR   join a running server instead of hosting
echo        /editor      open Unreal Editor instead of the game
echo        /wait        stay in the foreground until the game exits
echo        /check       report engine, build and map status, launch nothing
exit /b 0
