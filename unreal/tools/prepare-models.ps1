# Prépare les GLB du jeu pour Unreal (sorties : unreal\BestSlayer\SourceArt\, hors Git).
# - Fantassin : pris tel quel dans unreal\tools\props (corps sans cape, heros\fantassin_sans_cape.py), avec son .clips.json.
# - Modèles « godot_export » (Sévère, Demain-9, Brèche tels qu'en jeu) : exportés depuis Godot par le godot_script du
#   modèle (export_roster_glb.gd), avec leur fichier .clips.json.
# - Les autres : textures WebP du jeu Godot → PNG/JPEG embarqués (glb_webp_to_png.py).
# - Tous : pose de liaison ramenée à la pose de repos (glb_rest_pose.py).
# - Tank, Tireur, Pétard refaits pour Unreal : pris tels quels dans unreal\tools\props (enemy_trio.py, contrôle check_trio.py).
# - Faucheur, Fissureur (clé « dense ») : maillage de 15 à 22 000 triangles posé (glb_dense_mesh.py).
# - Fissureur : détails chauds ajoutés (glb_add_relief.py, relief\fissureur_warm.png).
# - Héros à cape, robe ou voile (BestSlayer\Data\etoffes.json) : os d'étoffe et poids ajoutés (glb_cloth.py), contrôlés.
# Usage : powershell -ExecutionPolicy Bypass -File unreal\tools\prepare-models.ps1 [-KeepGodotExport]
# -KeepGodotExport : garde un GLB « godot_export » déjà présent dans SourceArt (copié d'un autre poste) au lieu de le refaire.
param([switch]$KeepGodotExport)
# Il faut un Python 3 avec Pillow (« py -m pip install pillow ») et Godot 4.7.2 ($env:GODOT, sinon C:\Program Files\Godot).
$ErrorActionPreference = "Stop"
# Sortie de Python lue par un tube : en ANSI sur Windows, un seul caractère inconnu arrêterait le script
$env:PYTHONIOENCODING = ":backslashreplace"
$Root = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$Models = (Get-Content (Join-Path $PSScriptRoot "models.json") -Raw -Encoding UTF8 | ConvertFrom-Json).models
$Cloth = (Get-Content (Join-Path $Root "unreal\BestSlayer\Data\etoffes.json") -Raw -Encoding UTF8 | ConvertFrom-Json).heroes
$Python = if (Get-Command py -ErrorAction SilentlyContinue) { "py" } else { "python" }

function Find-Godot {
    if ($env:GODOT -and (Test-Path $env:GODOT)) { return $env:GODOT }
    $dir = "C:\Program Files\Godot"
    # La version « console » écrit dans le terminal ; sinon l'exécutable normal.
    foreach ($pattern in @("Godot_v4.7.2-stable_win64_console.exe", "Godot_v4.7.2-stable_win64.exe", "Godot*console*.exe", "Godot*.exe")) {
        $hit = Get-ChildItem -Path $dir -Filter $pattern -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($hit) { return $hit.FullName }
    }
    throw "Godot 4.7.2 introuvable : définir `$env:GODOT"
}

# Un modèle en échec n'arrête pas les autres ; la liste des échecs est donnée à la fin, avec un code de sortie 1
# (contrôle AAA R26 : l'appelant ne doit pas continuer comme si tout était prêt).
$Failed = @()
foreach ($m in $Models) {
    try {
        $dst = Join-Path $Root ("unreal\BestSlayer\SourceArt\" + $m.path + ".glb")
        New-Item -ItemType Directory -Force -Path (Split-Path $dst) | Out-Null
        # Pièces d'un boss qui se brise, maillon de sa chaîne : tirées de son GLB, sans texture ni os ; rien d'autre à préparer.
        if ($m.shatter_of -or $m.chain_of) {
            & $Python (Join-Path $PSScriptRoot "glb_shatter_pieces.py") $m.id $dst
            if ($LASTEXITCODE -ne 0) { throw "Découpe des pièces en échec : $dst" }
            Write-Host ("{0} prêt : {1}" -f $m.id, $dst)
            continue
        }
        if ($m.source -eq "godot_export" -and $KeepGodotExport -and (Test-Path $dst)) {
            Write-Host ("{0} : export Godot gardé ({1})" -f $m.id, $dst)
        } elseif ($m.source -eq "godot_export") {
            $godot = Find-Godot
            # Premier passage sur ce clone : Godot doit importer le projet avant de pouvoir charger les scènes.
            if (-not (Test-Path (Join-Path $Root ".godot\imported"))) {
                Write-Host "Import du projet Godot (première fois sur ce dossier)…"
                & $godot --headless --path $Root --import | Out-Null
            }
            Remove-Item $dst -ErrorAction SilentlyContinue
            # Héros du roster : godot_script (export_roster_glb.gd) + godot_args (id).
            $script = if ($m.godot_script) { $m.godot_script } else { "unreal/tools/export_fantassin_glb.gd" }
            $scriptArgs = @()
            if ($m.godot_args) { $scriptArgs += $m.godot_args }
            & $godot --headless --path $Root -s $script "--" @scriptArgs $dst
            if (-not (Test-Path $dst)) { throw "Export Godot en échec : $($m.id)" }
        } else {
            # Accessoires propres à Unreal (event_props.py) : GLB commités dans unreal\tools\props\, pas dans assets\.
            $src = if ($m.source -eq "unreal_props") { Join-Path $PSScriptRoot ("props\" + (Split-Path $m.path -Leaf) + ".glb") } else { Join-Path $Root ("assets\models\" + $m.path + ".glb") }
            & $Python (Join-Path $PSScriptRoot "glb_webp_to_png.py") $src $dst
            if ($LASTEXITCODE -ne 0) { throw "Conversion en échec : $src" }
            # Table des gestes, à côté du modèle : durées, boucles, instant d'impact (presentation.json > clips_sidecar).
            $clips = $src -replace '\.glb$', '.clips.json'
            if (Test-Path $clips) { Copy-Item $clips ($dst -replace '\.glb$', '.clips.json') -Force }
        }
        # Pose de liaison = pose de repos : sinon Interchange pose le Fantassin enfoncé de 86 cm (sans effet sur les autres).
        & $Python (Join-Path $PSScriptRoot "glb_rest_pose.py") $dst $dst
        if ($LASTEXITCODE -ne 0) { throw "Correction de la pose en échec : $dst" }
        # Maillage dense des ennemis (tools\dense\, tiré des modèles d'origine : 15 à 22 000 triangles au lieu de 6 000).
        if ($m.dense) {
            & $Python (Join-Path $PSScriptRoot "glb_dense_mesh.py") $m.id $dst
            if ($LASTEXITCODE -ne 0) { throw "Maillage dense en échec : $dst" }
        }
        # Accessoires des boss : squelette d'un seul os retiré, le jeu les pose en StaticMesh.
        if ($m.kind -eq "static") {
            & $Python (Join-Path $PSScriptRoot "glb_unskin.py") $dst
            if ($LASTEXITCODE -ne 0) { throw "Squelette non retiré : $dst" }
        }
        # Sens : l'avant d'un personnage doit être en +Z glTF, comme le Fantassin (sinon il court à reculons dans Unreal).
        if (-not $m.kind) {
            & $Python (Join-Path $PSScriptRoot "check_models.py") "--sens" $dst
            if ($LASTEXITCODE -ne 0) { throw "Modèle tourné à l'envers : $dst" }
        }
        # Corps découpé en pièces (Grand Recycleur) : son arrivée le montre morceau par morceau.
        if ($m.split_parts) {
            & $Python (Join-Path $PSScriptRoot "glb_split_parts.py") $m.id $dst
            if ($LASTEXITCODE -ne 0) { throw "Découpe en pièces en échec : $dst" }
        }
        # Relief cuit (bake_relief.py, cartes commitées dans tools\relief\) pour les ennemis qui n'ont qu'une couleur.
        if ($m.relief) {
            & $Python (Join-Path $PSScriptRoot "glb_add_relief.py") $m.id $dst
            if ($LASTEXITCODE -ne 0) { throw "Ajout du relief en échec : $dst" }
        } elseif (Test-Path (Join-Path $PSScriptRoot ("relief\{0}_warm.png" -f $m.id))) {
            # Modèle qui a ses propres cartes (Fissureur) : seulement les détails chauds cuits (bake_warm_glow.py).
            & $Python (Join-Path $PSScriptRoot "glb_add_relief.py") $m.id $dst "--warm-only"
            if ($LASTEXITCODE -ne 0) { throw "Ajout des détails chauds en échec : $dst" }
        }
        # Normales soudées aux coutures d'UV (models.json > smooth_normals) : plis des îlots Tripo, sinon facettes de près.
        if ($m.smooth_normals) {
            & $Python (Join-Path $PSScriptRoot "glb_smooth_normals.py") $dst $m.smooth_normals.angle_deg
            if ($LASTEXITCODE -ne 0) { throw "Lissage des normales en échec : $dst" }
        }
        # Étoffes : chaînes d'os de la cape, de la robe ou du voile. Sans elles la simulation n'a rien à bouger (V3).
        # waiting : le corps n'a pas encore sa cape, rien à poser.
        if (($Cloth.PSObject.Properties.Name -contains $m.id) -and -not $Cloth.($m.id).waiting) {
            & $Python (Join-Path $PSScriptRoot "glb_cloth.py") $m.id $dst
            if ($LASTEXITCODE -ne 0) { throw "Os d'étoffe non posés : $dst" }
            & $Python (Join-Path $PSScriptRoot "check_models.py") "--etoffes" $m.id $dst
            if ($LASTEXITCODE -ne 0) { throw "Étoffe activée sans ses os : $dst" }
        }
        Write-Host ("{0} prêt : {1}" -f $m.id, $dst)
    } catch {
        Write-Host ("ÉCHEC {0} : {1}" -f $m.id, $_.Exception.Message) -ForegroundColor Red
        $Failed += $m.id
    }
}
if ($Failed.Count -gt 0) {
    Write-Host ("Préparation en échec pour : {0}" -f ($Failed -join ", ")) -ForegroundColor Red
    exit 1
}
Write-Host "Modèles prêts dans unreal\BestSlayer\SourceArt\"
