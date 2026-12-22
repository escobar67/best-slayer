# La Fonderie sur Unreal : compile, crée matériaux + carte, lance les tests de l'arène, puis la validation en jeu
# (déplacement du héros, saut sur un socle, contournement par les ennemis, captures depuis la caméra de jeu).
# Usage (PowerShell, depuis le clone) :  powershell -ExecutionPolicy Bypass -File unreal\tools\arena\validate-fonderie.ps1
# Options : -EngineDir "D:\Epic Games\UE_5.9" ; -SkipBuild (ne pas recompiler) ; -SkipAssets (ne pas refaire matériaux et carte)
param(
    [string]$EngineDir = "",
    [switch]$SkipBuild,
    [switch]$SkipAssets
)
$ErrorActionPreference = "Stop"

if (-not $EngineDir) {
    $candidats = @((Join-Path $env:USERPROFILE "Epic Games\UE_5.9"), "C:\Program Files\Epic Games\UE_5.9")
    $EngineDir = $candidats | Where-Object { Test-Path (Join-Path $_ "Engine\Build\Build.version") } | Select-Object -First 1
    if (-not $EngineDir) { throw "Unreal 5.9 introuvable (préciser -EngineDir)" }
}
$Project = (Resolve-Path (Join-Path $PSScriptRoot "..\..\BestSlayer\BestSlayer.uproject")).Path
$Saved = Join-Path (Split-Path $Project) "Saved"
$Build = Join-Path $EngineDir "Engine\Build\BatchFiles\Build.bat"
$EditorCmd = Join-Path $EngineDir "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$Editor = Join-Path $EngineDir "Engine\Binaries\Win64\UnrealEditor.exe"
$Script = (Resolve-Path (Join-Path $PSScriptRoot "build_fonderie.py")).Path

if (-not $SkipBuild) {
    Write-Host "== Compilation de BestSlayerEditor =="
    & $Build BestSlayerEditor Win64 Development "-Project=$Project" -WaitMutex
    if ($LASTEXITCODE -ne 0) { throw "Compilation en échec (code $LASTEXITCODE)" }
}

if (-not $SkipAssets) {
    Write-Host "== Matériaux PBR et carte L_Fonderie =="
    & $EditorCmd $Project -run=pythonscript "-script=$Script" -AllowCommandletRendering -unattended -NoLiveCoding "-ini:Engine:[/Script/Engine.RendererSettings]:r.RayTracing=False,[/Script/Engine.RendererSettings]:r.Lumen.HardwareRayTracing=False,[/Script/Engine.RendererSettings]:r.PathTracing=False" -stdout -FullStdOutLogOutput
    if (-not (Test-Path (Join-Path (Split-Path $Project) "Content\BestSlayer\Maps\L_Fonderie.umap"))) {
        Write-Host "Carte absente après le commandlet : nouvel essai dans l'éditeur (-ExecutePythonScript)"
        & $Editor $Project "-ExecutePythonScript=$Script" -unattended -NoLiveCoding "-ini:Engine:[/Script/Engine.RendererSettings]:r.RayTracing=False,[/Script/Engine.RendererSettings]:r.Lumen.HardwareRayTracing=False,[/Script/Engine.RendererSettings]:r.PathTracing=False" | Out-Null
    }
    Get-Content (Join-Path $Saved "arena-build.json") -ErrorAction SilentlyContinue
}
if (-not (Test-Path (Join-Path (Split-Path $Project) "Content\BestSlayer\Maps\L_Fonderie.umap"))) {
    throw "Carte L_Fonderie absente : voir l'erreur Python dans Saved\Logs\BestSlayer.log (la validation en jeu resterait bloquée)"
}

Write-Host "== Tests BestSlayer.Arena =="
$Log = Join-Path $Saved "tests-arene.log"
& $EditorCmd $Project "-ExecCmds=Automation RunTests BestSlayer.Arena; Quit" -unattended -NoLiveCoding -nullrhi -stdout -FullStdOutLogOutput "-abslog=$Log" "-ReportExportPath=$(Join-Path $Saved 'RapportTestsArene')"
$testCode = $LASTEXITCODE
Select-String -Path $Log -Pattern "Test Completed|Passage le plus|Contremaître|Error:" | ForEach-Object { $_.Line }

Write-Host "== Validation en jeu (fenêtre 1920 x 1080, se ferme seule) =="
$ProbeDir = Join-Path $Saved "ArenaProbe"
Remove-Item -Recurse -Force $ProbeDir -ErrorAction SilentlyContinue
$probeLog = Join-Path $Saved "validation-arene.log"
& $Editor $Project "/Game/BestSlayer/Maps/L_Fonderie?game=/Script/BestSlayer.BSArenaProbeGameMode" -game -windowed -ResX=1920 -ResY=1080 -NoSound -NoLiveCoding "-ini:Engine:[/Script/Engine.RendererSettings]:r.RayTracing=False,[/Script/Engine.RendererSettings]:r.Lumen.HardwareRayTracing=False,[/Script/Engine.RendererSettings]:r.PathTracing=False" "-abslog=$probeLog" | Out-Null
Select-String -Path $probeLog -Pattern "Validation|BS_ARENA_PROBE|Arène" | ForEach-Object { $_.Line }
Get-ChildItem $ProbeDir -ErrorAction SilentlyContinue | ForEach-Object { $_.FullName }

if ($testCode -ne 0) { throw "Tests de l'arène en échec (code $testCode), journal : $Log" }
# la sonde en jeu sort toujours avec le code 0 : son verdict est la ligne BS_ARENA_PROBE du journal
$verdict = Select-String -Path $probeLog -Pattern "BS_ARENA_PROBE (OK|ECHEC)" | Select-Object -Last 1
if (-not $verdict) { throw "Validation en jeu sans verdict (fenêtre fermée trop tôt ?), journal : $probeLog" }
if ($verdict.Matches[0].Groups[1].Value -ne "OK") { throw "Validation en jeu en ÉCHEC, rapport : $(Join-Path $ProbeDir 'fonderie-probe.json')" }
Write-Host "Terminé. Rapport : $(Join-Path $ProbeDir 'fonderie-probe.json')"
