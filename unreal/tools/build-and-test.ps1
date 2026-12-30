# Compile Best Slayer (Unreal) et lance ses tests automatiques (PC Windows).
# Usage (PowerShell, depuis le clone) :  powershell -ExecutionPolicy Bypass -File unreal\tools\build-and-test.ps1
# Option : -EngineDir "D:\Epic Games\UE_5.9" si Unreal n'est dans aucun des emplacements cherchés ci-dessous.
param(
    [string]$EngineDir = ""
)
$ErrorActionPreference = "Stop"

if (-not $EngineDir) {
    # Le lanceur Epic installe soit dans Program Files, soit dans le dossier de l'utilisateur.
    $candidats = @(
        (Join-Path $env:USERPROFILE "Epic Games\UE_5.9"),
        "C:\Program Files\Epic Games\UE_5.9"
    )
    $EngineDir = $candidats | Where-Object { Test-Path (Join-Path $_ "Engine\Build\Build.version") } | Select-Object -First 1
    if (-not $EngineDir) { throw "Unreal 5.9 introuvable dans : $($candidats -join ' ; ') (préciser -EngineDir)" }
}
Write-Host "Moteur : $EngineDir"

$Project = (Resolve-Path (Join-Path $PSScriptRoot "..\BestSlayer\BestSlayer.uproject")).Path
# Build.bat active le .NET embarqué par le moteur ; UnrealBuildTool.exe lancé seul exige un .NET installé sur le système.
$Build = Join-Path $EngineDir "Engine\Build\BatchFiles\Build.bat"
$Editor = Join-Path $EngineDir "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
foreach ($f in @($Build, $Editor)) {
    if (-not (Test-Path $f)) { throw "Introuvable : $f (préciser -EngineDir)" }
}

Write-Host "== Compilation de BestSlayerEditor =="
& $Build BestSlayerEditor Win64 Development "-Project=$Project" -WaitMutex
if ($LASTEXITCODE -ne 0) { throw "Compilation en échec (code $LASTEXITCODE)" }

# -BSSansReglages : ces tests comparent le jeu à Godot, sans Data/reglages (voir son README)
Write-Host "== Tests BestSlayer.* =="
$Log = Join-Path $PSScriptRoot "..\BestSlayer\Saved\tests-derniere-execution.log"
$Report = Join-Path $PSScriptRoot "..\BestSlayer\Saved\RapportTests"
& $Editor $Project "-ExecCmds=Automation RunTests BestSlayer.; Quit" -BSSansReglages -unattended -nullrhi -stdout -FullStdOutLogOutput "-abslog=$Log" "-ReportExportPath=$Report"
$code = $LASTEXITCODE
Select-String -Path $Log -Pattern "Test Completed|TEST COMPLETE|Error:" | ForEach-Object { $_.Line }
if ($code -ne 0) { throw "Tests en échec (code $code), journal : $Log" }
Write-Host "Tests verts."
