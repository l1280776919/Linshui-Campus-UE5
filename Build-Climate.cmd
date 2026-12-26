@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "ENGINE=%ProgramFiles%\Epic Games\UE_5.9"
if defined LS_UE_ROOT set "ENGINE=%LS_UE_ROOT%"
set "TOOL=%ENGINE%\Engine\Build\BatchFiles\Build.bat"
set "PROJECT=%~dp0Campus\Campus.uproject"
set "PLUGIN=%~dp0Campus\Plugins\CampusClimate\CampusClimate.uplugin"
if not exist "%TOOL%" (
    echo Missing UE 5.9 Build.bat. Set LS_UE_ROOT to the folder containing Engine.
    exit /b 1
)
if not exist "%PROJECT%" exit /b 1
if not exist "%PLUGIN%" exit /b 1
call "%TOOL%" UnrealEditor Win64 Development "-Project=%PROJECT%" "-Plugin=%PLUGIN%" -NoEngineChanges -NoHotReloadFromIDE -NoUBA -NoLiveCoding -MaxParallelActions=3
if errorlevel 1 exit /b 1
if not exist "%~dp0Campus\Plugins\CampusClimate\Binaries\Win64\UnrealEditor-CampusClimate.dll" exit /b 1
echo Build complete. Run Open-Classroom.cmd or Edit-Island.cmd.
exit /b 0
