# Compile la mini-version Unreal de Best Slayer et lance ses tests automatiques (PC Windows).
# Usage (PowerShell, depuis le clone) :  powershell -ExecutionPolicy Bypass -File unreal\tools\build-and-test.ps1
# Option : -EngineDir "D:\Epic Games\UE_5.9" si Unreal n'est pas à l'emplacement par défaut.
param(
    [string]$EngineDir = "C:\Program Files\Epic Games\UE_5.9"
)
$ErrorActionPreference = "Stop"

$Project = (Resolve-Path (Join-Path $PSScriptRoot "..\BestSlayer\BestSlayer.uproject")).Path
$Ubt = Join-Path $EngineDir "Engine\Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.exe"
$Editor = Join-Path $EngineDir "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
foreach ($f in @($Ubt, $Editor)) {
    if (-not (Test-Path $f)) { throw "Introuvable : $f (préciser -EngineDir)" }
}

Write-Host "== Compilation de BestSlayerEditor =="
& $Ubt BestSlayerEditor Win64 Development "-Project=$Project" -WaitMutex
if ($LASTEXITCODE -ne 0) { throw "Compilation en échec (code $LASTEXITCODE)" }

Write-Host "== Tests BestSlayer.* =="
$Log = Join-Path $PSScriptRoot "..\BestSlayer\Saved\tests-derniere-execution.log"
$Report = Join-Path $PSScriptRoot "..\BestSlayer\Saved\RapportTests"
& $Editor $Project "-ExecCmds=Automation RunTests BestSlayer.; Quit" -unattended -nullrhi -stdout -FullStdOutLogOutput "-abslog=$Log" "-ReportExportPath=$Report"
$code = $LASTEXITCODE
Select-String -Path $Log -Pattern "Test Completed|TEST COMPLETE|Error:" | ForEach-Object { $_.Line }
if ($code -ne 0) { throw "Tests en échec (code $code), journal : $Log" }
Write-Host "Tests verts."
