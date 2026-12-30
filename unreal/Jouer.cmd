@echo off
setlocal
set "Editor=%USERPROFILE%\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%Editor%" set "Editor=%ProgramFiles%\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%Editor%" (
    echo Unreal Engine 5.9 introuvable.
    pause
    exit /b 1
)
if not exist "%~dp0BestSlayer\Content\BestSlayer\Maps\L_Fonderie.umap" (
    echo Construire La Fonderie et importer les personnages selon unreal\README.md.
    pause
    exit /b 1
)
start "Best Slayer" "%Editor%" "%~dp0BestSlayer\BestSlayer.uproject" /Game/BestSlayer/Maps/L_Fonderie -game -windowed -ResX=1600 -ResY=900 -NoLiveCoding -ModelContextProtocolPort=0 "-ini:Engine:[/Script/Engine.RendererSettings]:r.RayTracing=False,[/Script/Engine.RendererSettings]:r.Lumen.HardwareRayTracing=False,[/Script/Engine.RendererSettings]:r.MegaLights.EnableForProject=False"
