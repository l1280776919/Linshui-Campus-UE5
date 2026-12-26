@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "PROJECT=%~dp0Campus\Campus.uproject"
set "BINARY=Engine\Binaries\Win64\UnrealEditor.exe"
set "UE=%ProgramFiles%\Epic Games\UE_5.9\%BINARY%"
if defined LS_UE_ROOT set "UE=%LS_UE_ROOT%\%BINARY%"

set "POSE=16400 -2466 136 3 175.236 0"
set "QUALITY="
set "DRY_RUN="
set "LEVEL=Island"
set "LS_SKY=Sun"
set "LS_AUTO="
set "LS_CLOCK=09:45"
set "LS_RATE=30"
set "LS_CHEAP="
set "AUDIO="
set "LS_LANDING="
set "FAST_CVARS=r.Lumen.Reflections.DownsampleFactor 2,r.Lumen.ScreenProbeGather.DownsampleFactor 24,r.Lumen.TranslucencyReflections.FrontLayer.Enable 0,r.TSR.History.ScreenPercentage 100,r.Shadow.Virtual.ResolutionLodBiasDirectional -0.5,r.VolumetricFog.GridPixelSize 16,r.VolumetricFog.GridSizeZ 64"
:args
if "%~1"=="" goto launch
if /i "%~1"=="-DryRun" (set "DRY_RUN=1" & goto next)
if /i "%~1"=="-AutoWeather" (set "LS_AUTO=-LSAutoWeather" & set "LS_SKY=Sun" & goto next)
for %%W in (Sun Cloud Drizzle Rain Storm AfterRain) do if /i "%~1"=="-%%W" (set "LS_SKY=%%W" & set "LS_AUTO=" & goto next)
if /i "%~1"=="-Dawn" (set "LS_CLOCK=06:25" & goto next)
if /i "%~1"=="-Dusk" (set "LS_CLOCK=19:19" & goto next)
if /i "%~1"=="-Night" (set "LS_CLOCK=21:05" & goto next)
if /i "%~1"=="-PauseClock" (set "LS_RATE=0" & goto next)
if /i "%~1"=="-Time" (
    set "LS_CLOCK=%~2"
    shift
    goto next
)
if /i "%~1"=="-Rate" (
    set "LS_RATE=%~2"
    shift
    goto next
)
if /i "%~1"=="-Silent" (set "AUDIO=-nosound" & goto next)
if /i "%~1"=="-Fast" (set "QUALITY=%FAST_CVARS%," & set "LS_CHEAP=-LSLightRainFX" & goto next)
for %%L in (Classroom Qiwen Xiushen Gezhi Wusi Wugan Computer Office Canteen Dining North) do if /i "%~1"=="-%%L" (set "LS_LANDING=%%L" & goto next)
set "LS_LANDING="
if /i "%~1"=="-Northeast" (set "POSE=2700 -10095 206 3 0 0" & goto next)
if /i "%~1"=="-EastLane" (set "POSE=7445 -13940 479 2 91 0" & goto next)
if /i "%~1"=="-Junction" (set "POSE=-5900 -11164 478 351 -14 0" & goto next)
if /i "%~1"=="-Parking" (set "POSE=11150 -2440 475 356 -69 0" & goto next)
if /i "%~1"=="-Main" (set "POSE=-15000 -17100 488 4 90 0" & goto next)
if /i "%~1"=="-West" (set "POSE=-8608 412 130 5 180 0" & goto next)
if /i "%~1"=="-Yard" (set "POSE=-5500 -9915 477 -4 0 0" & goto next)
if /i "%~1"=="-Stand" (set "POSE=-200 3550 130 6 90 0" & goto next)
:usage
echo Usage: Open-Island.cmd [-Fast] [-Silent] [weather] [time] [location] [-DryRun]
echo Weather: -Sun -Cloud -Drizzle -Rain -Storm -AfterRain -AutoWeather
echo Time:    -Dawn -Dusk -Night -Time HH:MM -Rate 0^|1^|30^|120^|600 -PauseClock
echo Locations: -Main -West -Yard -Stand -Junction -Parking -Northeast -EastLane
echo            -Classroom -Qiwen -Xiushen -Gezhi -Wusi -Wugan -Computer -Office -Canteen -Dining -North
exit /b 2
:next
shift
goto args

:launch
if /i "%LS_SKY%"=="Cloud" set "LEVEL=IslandCloud"
for %%W in (Drizzle Rain Storm AfterRain) do if /i "%LS_SKY%"=="%%W" set "LEVEL=IslandRain"
if not defined LS_CLOCK goto usage
if not defined LS_RATE goto usage
set "LS_VALID_RATE="
for %%X in (0 1 30 120 600) do if "%LS_RATE%"=="%%X" set "LS_VALID_RATE=1"
if not defined LS_VALID_RATE goto usage
if "%LS_CLOCK%"=="09:45" goto timeok
if /i "%LS_CLOCK%"=="06:25" goto timeok
if /i "%LS_CLOCK%"=="19:19" goto timeok
if /i "%LS_CLOCK%"=="21:05" goto timeok
powershell.exe -NoLogo -NoProfile -NonInteractive -Command "if($env:LS_CLOCK -notmatch '^(?:[01]?[0-9]|2[0-3]):[0-5][0-9]$'){exit 2}"
if errorlevel 1 goto usage
:timeok
if not defined LS_LANDING goto resolved
set "LS_LANDINGS=%~dp0Scripts\landings.json"
set "POSE="
for /f "usebackq delims=" %%P in (`powershell.exe -NoLogo -NoProfile -NonInteractive -Command "$ErrorActionPreference='Stop'; $cfg = ConvertFrom-Json -InputObject ([IO.File]::ReadAllText($env:LS_LANDINGS)); $p=$cfg.($env:LS_LANDING); if($p.Count -eq 6){[double[]]$p -join ' '}"`) do set "POSE=%%P"
if not defined POSE (
    echo Missing campus location %LS_LANDING% in "%LS_LANDINGS%".
    goto error
)
:resolved
if not exist "%UE%" (
    echo Could not find "%UE%". Set LS_UE_ROOT to the Unreal Engine 5.9 installation directory.
    goto error
)
if not exist "%PROJECT%" (
    echo Missing project "%PROJECT%".
    goto error
)
if not exist "%~dp0Campus\Content\Maps\%LEVEL%.umap" (
    echo Missing %LEVEL%.umap under Campus\Content\Maps.
    goto error
)
rem The HUD restores screen percentage and frame limit from the player's save.
set "SPAWN=Editor.AsyncTextureCompilationFinishAll,defer defer defer defer defer BugItGo %POSE%,defer defer defer defer defer defer defer defer defer Walk"
set "OPTIONS=/Game/Maps/%LEVEL% -game -nosplash -NoLiveCoding -windowed -ResX=1600 -ResY=900 -ini:Engine:[DevOptions.Shaders]:bAllowAsynchronousShaderCompiling=False -LSWeather=%LS_SKY% -LSClock=%LS_CLOCK% -LSRate=%LS_RATE% %LS_AUTO% %LS_CHEAP% %AUDIO%"
if defined DRY_RUN (
    echo "%UE%"
    echo "%PROJECT%"
    echo %OPTIONS%
    echo %QUALITY%%SPAWN%
    exit /b 0
)
if not exist "%~dp0Campus\Plugins\CampusClimate\Binaries\Win64\UnrealEditor-CampusClimate.dll" (
    echo Run Build-Climate.cmd first to compile the campus plugin.
    exit /b 1
)
start "" "%UE%" "%PROJECT%" %OPTIONS% -ExecCmds="%QUALITY%%SPAWN%"
if not errorlevel 1 exit /b 0
echo Failed to start the campus.
:error
if defined DRY_RUN exit /b 1
pause
exit /b 1

