# Filme une courte scène d'un héros dans le jeu (filmer_heros.py), puis monte la vidéo.
# powershell -ExecutionPolicy Bypass -File unreal\tools\heros\filmer_heros.ps1 -Projet <...\BestSlayer.uproject> -Nom pack [-Pack 0]
param(
    [Parameter(Mandatory = $true)][string]$Projet,
    [Parameter(Mandatory = $true)][string]$Nom,
    [int]$Pack = 1,
    [string]$Heros = "fantassin",
    [string]$Moments = "",   # « mort,ultime » : seulement ces moments de la scène ; vide : tous
    [string]$Sortie = "$env:USERPROFILE\Documents\bs-preuves\packs-anim",
    [string]$Ffmpeg = "",
    [string]$EngineDir = "$env:USERPROFILE\Epic Games\UE_5.9"
)
$ErrorActionPreference = "Stop"
$Projet = (Resolve-Path $Projet).Path
$Dossier = Join-Path $Sortie $Nom
New-Item -ItemType Directory -Force $Dossier | Out-Null
$Captures = Join-Path (Split-Path $Projet) "Saved\Screenshots\WindowsEditor"
$Avant = @{}
if (Test-Path $Captures) { Get-ChildItem $Captures -Filter *.png | ForEach-Object { $Avant[$_.Name] = $true } }

$env:BS_FILM_SORTIE = $Dossier
$env:BS_FILM_MOMENTS = $Moments
$env:BS_FILM_HEROS = $Heros
$Script = (Join-Path $PSScriptRoot "filmer_heros.py").Replace("\", "/")
# Jamais -BSSansReglages ici : le film montrerait les valeurs de Godot, pas le jeu que le joueur a en main
$Arguments = "`"$Projet`" `"/Game/BestSlayer/Maps/L_Fonderie?game=/Script/BestSlayer.BSMatchGameMode?BSHero=$Heros`" -game -windowed -ResX=1280 -ResY=720" +
    " -BSNoMenu -BSSeed=7 -UseFixedTimeStep -FPS=30 -nosound -unattended -NoLiveCoding -ForceEnablePython" +
    " `"-dpcvars=bs.Anim.Pack=$Pack`" `"-ExecCmds=py $Script`" `"-abslog=$Dossier\jeu.log`""
$Jeu = Start-Process (Join-Path $EngineDir "Engine\Binaries\Win64\UnrealEditor.exe") $Arguments -PassThru
if (-not $Jeu.WaitForExit(480000)) { $Jeu.Kill(); throw "Scène trop longue, jeu lancé ici arrêté (journal : $Dossier\jeu.log)" }

# Seules les images prises par ce lancement quittent le dossier du jeu
$Images = Get-ChildItem $Captures -Filter *.png | Where-Object { -not $Avant[$_.Name] } | Sort-Object Name
New-Item -ItemType Directory -Force "$Dossier\images" | Out-Null
Get-ChildItem "$Dossier\images" -Filter *.png | Remove-Item   # images de la prise précédente du même nom
$i = 0
foreach ($Image in $Images) { Move-Item $Image.FullName ("$Dossier\images\{0:D5}.png" -f $i) -Force; $i++ }
Write-Host "$i images"
if (-not $Ffmpeg) { $Ffmpeg = (Get-Command ffmpeg -ErrorAction SilentlyContinue).Source }
if ($Ffmpeg -and $i -gt 0) {
    & $Ffmpeg -y -loglevel error -framerate 30 -i "$Dossier\images\%05d.png" -c:v libx264 -crf 23 -maxrate 3500k -bufsize 7000k -pix_fmt yuv420p "$Sortie\$Heros-$Nom.mp4"
    Get-Item "$Sortie\$Heros-$Nom.mp4" | ForEach-Object { "{0} : {1:N1} Mo" -f $_.FullName, ($_.Length / 1MB) }
}
