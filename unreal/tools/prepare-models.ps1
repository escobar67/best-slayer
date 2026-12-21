# Prépare les GLB de la mini-version pour Unreal : textures WebP du jeu Godot → PNG/JPEG embarqués.
# Usage : powershell -ExecutionPolicy Bypass -File unreal\tools\prepare-models.ps1
# Il faut un Python 3 avec Pillow (« py -m pip install pillow »). Sorties : unreal\BestSlayer\SourceArt\ (hors Git).
$ErrorActionPreference = "Stop"
$Root = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$Models = (Get-Content (Join-Path $PSScriptRoot "models.json") -Raw -Encoding UTF8 | ConvertFrom-Json).models
$Python = if (Get-Command py -ErrorAction SilentlyContinue) { "py" } else { "python" }
foreach ($m in $Models) {
    $src = Join-Path $Root ("assets\models\" + $m.path + ".glb")
    $dst = Join-Path $Root ("unreal\BestSlayer\SourceArt\" + $m.path + ".glb")
    New-Item -ItemType Directory -Force -Path (Split-Path $dst) | Out-Null
    & $Python (Join-Path $PSScriptRoot "glb_webp_to_png.py") $src $dst
    if ($LASTEXITCODE -ne 0) { throw "Conversion en échec : $src" }
}
Write-Host "Modèles prêts dans unreal\BestSlayer\SourceArt\"
