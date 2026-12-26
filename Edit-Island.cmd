@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "EDITOR=Engine\Binaries\Win64\UnrealEditor.exe"
set "UE=%ProgramFiles%\Epic Games\UE_5.9\%EDITOR%"
if defined LS_UE_ROOT set "UE=%LS_UE_ROOT%\%EDITOR%"
set "PROJECT=%~dp0Campus\Campus.uproject"
if not exist "%UE%" (
    echo Set LS_UE_ROOT to the Unreal Engine 5.9 installation directory.
    exit /b 1
)
if not exist "%PROJECT%" exit /b 1
if /i "%~1"=="-DryRun" (
    echo "%UE%" "%PROJECT%" /Game/Maps/Island -NoLiveCoding
    exit /b 0
)
if not exist "%~dp0Campus\Plugins\CampusClimate\Binaries\Win64\UnrealEditor-CampusClimate.dll" (
    echo Run Build-Climate.cmd first to compile the campus plugin.
    exit /b 1
)
start "" "%UE%" "%PROJECT%" /Game/Maps/Island -NoLiveCoding
