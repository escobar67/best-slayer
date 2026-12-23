# Cycle unique du matin (PC Windows allumé peu de temps) : tout s'enchaîne sans question, le plus utile d'abord, et
# chaque étape pousse ses preuves avant la suivante (le PC peut s'éteindre à tout moment).
#   1. compilation  2. tests BestSlayer.*  3. matériaux  4. partie de contrôle jusqu'au boss  5. sonde de l'arène
# Usage : powershell -ExecutionPolicy Bypass -File unreal\tools\matin.ps1 [-BudgetMinutes 10] [-ProofsDir <dossier>]
# Retour du PC après une longue absence : ajouter -Retour (sans contrainte de temps). En plus : modèles 3D préparés et
# réimportés, sons, cartes de la Fonderie et du Radôme refaites, puis une partie complète par héros et par boss.
# À lancer dans le worktree du fil d’intégration, sur le commit à vérifier, sans éditeur Unreal ouvert.
# Compilation rouge : le journal et la liste des erreurs sont poussés ; les dossiers isolés en faute (partie complète, menus,
# Radôme, Astrarique, objets) sont écartés et la compilation repart ; sinon le script s'arrête (code 1). Le repli est la
# branche claude/project-thread-4xk2a2, déjà verte. Corriger les erreurs puis relancer : la compilation est incrémentale.
param(
    [string]$EngineDir = "",
    [double]$BudgetMinutes = 10,
    [string]$ProofsBranch = "claude/project-thread-4xk2a2-preuves",
    [string]$ProofsDir = "",
    [switch]$SkipBuild,
    [switch]$Retour
)
if ($Retour -and -not $PSBoundParameters.ContainsKey("BudgetMinutes")) { $BudgetMinutes = 600 }
$ErrorActionPreference = "Continue"
$Clock = [System.Diagnostics.Stopwatch]::StartNew()
$Root = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$Project = Join-Path $Root "unreal\BestSlayer\BestSlayer.uproject"
$Saved = Join-Path $Root "unreal\BestSlayer\Saved"
$Commit = (git -C $Root rev-parse --short=8 HEAD)
$Stamp = Get-Date -Format "yyyy-MM-dd-HHmm"
$Rel = "production\qa\evidence\unreal-matin-$Stamp"
$Resume = [ordered]@{ commit = $Commit; debut = $Stamp; compilation = "pas lancee"; tests = "pas lances"; materiaux = "pas lances"; partie = "pas lancee"; sonde = "pas lancee" }

if (-not $EngineDir) {
    $candidats = @((Join-Path $env:USERPROFILE "Epic Games\UE_5.9"), "C:\Program Files\Epic Games\UE_5.9")
    $EngineDir = $candidats | Where-Object { Test-Path (Join-Path $_ "Engine\Build\Build.version") } | Select-Object -First 1
}
if (-not $EngineDir) { Write-Host "Unreal 5.9 introuvable (-EngineDir)"; exit 2 }
$Build = Join-Path $EngineDir "Engine\Build\BatchFiles\Build.bat"
$EditorCmd = Join-Path $EngineDir "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$Editor = Join-Path $EngineDir "Engine\Binaries\Win64\UnrealEditor.exe"
New-Item -ItemType Directory -Force -Path $Saved | Out-Null

function Left { return $BudgetMinutes * 60 - $Clock.Elapsed.TotalSeconds }

# Worktree séparé pour les preuves : la branche de travail n'est jamais touchée
if (-not $ProofsDir) { $ProofsDir = Join-Path (Split-Path $Root) "bs-preuves" }
git -C $Root fetch -q origin $ProofsBranch
$Tip = (git -C $Root rev-parse FETCH_HEAD)
if (-not (Test-Path (Join-Path $ProofsDir ".git"))) {
    git -C $Root worktree add --no-checkout --detach $ProofsDir $Tip | Out-Null
    git -C $ProofsDir sparse-checkout set --no-cone "/$($Rel.Replace('\','/'))/" | Out-Null
    git -C $ProofsDir checkout -q --detach $Tip
} else {
    git -C $ProofsDir checkout -q --detach $Tip
    git -C $ProofsDir sparse-checkout set --no-cone "/$($Rel.Replace('\','/'))/" | Out-Null
}
$Out = Join-Path $ProofsDir $Rel
New-Item -ItemType Directory -Force -Path $Out | Out-Null

function Push-Proofs([string]$What) {
    $Resume["secondes"] = [int]$Clock.Elapsed.TotalSeconds
    $Resume | ConvertTo-Json | Set-Content -Encoding UTF8 (Join-Path $Out "resume.json")
    git -C $ProofsDir add -f --sparse -- $Rel.Replace('\','/')
    git -C $ProofsDir commit -q -m "docs(qa): matin Unreal ($What), commit $Commit" -m "Réécriture Unreal (PR 457)."
    git -C $ProofsDir push -q origin "HEAD:refs/heads/$ProofsBranch"
    if ($LASTEXITCODE -ne 0) {
        git -C $ProofsDir pull -q --rebase origin $ProofsBranch
        git -C $ProofsDir push -q origin "HEAD:refs/heads/$ProofsBranch"
    }
    Write-Host ("[{0:n0} s] {1} : preuves poussees" -f $Clock.Elapsed.TotalSeconds, $What)
}

# Lance un programme avec une limite de temps ; $true s'il a fini seul. Arguments : une seule ligne, déjà entre guillemets.
function Run-Limited([string]$Exe, [string]$ArgLine, [double]$Seconds) {
    $p = Start-Process -FilePath $Exe -ArgumentList $ArgLine -PassThru
    $null = $p.Handle # garde ExitCode lisible après la fin
    if (-not $p.WaitForExit([int]([math]::Max($Seconds, 5) * 1000))) {
        # seulement le programme lance ici, par son numero
        Stop-Process -Id $p.Id -Force
        $script:LastCode = -1
        return $false
    }
    $script:LastCode = $p.ExitCode
    return $true
}

# --- 1. Compilation ---------------------------------------------------------------------------------------------------
# Dossiers dont rien d'autre ne dépend (ni la partie de contrôle) : s'ils ne compilent pas, ils sont écartés du disque et la
# compilation repart sans eux ; le reste du lot est ainsi vérifié quand même. Remis en place à la fin du script.
$Src = Join-Path $Root "unreal\BestSlayer\Source\BestSlayer"
$Aside = Join-Path $Saved "ecartes"
$Groupes = [ordered]@{
    "partie complete (Match, moteur)" = @{ motif = "BSMatch(?!Run|State|Rules|Events|Test|Phase)[A-Z]"; fichiers = @("*\Match\BSMatch*", "*\Tests\BSMatchPlayTest.cpp"); garder = "^BSMatch(Run|State|Rules|Events)\." }
    "menus"      = @{ motif = "BSMenu"; fichiers = @("*\UI\Menus\*", "*\Tests\BSMenusTest.cpp"); garder = "" }
    "Radome"     = @{ motif = "BSRadome"; fichiers = @("*\Arena\Radome\*"); garder = "" }
    "Astrarique" = @{ motif = "BSAstrarique"; fichiers = @("*\Bosses\Astrarique\*", "*\Tests\BSAstrarique*"); garder = "" }
    "objets"     = @{ motif = "\\Items\\"; fichiers = @("*\Items\*"); garder = "" }
    # Forge en partie et hub : les menus et la partie complete les appellent, ils suivent a l'essai suivant
    "Hub"        = @{ motif = "\\Hub\\"; fichiers = @("*\Hub\*"); garder = "" }
}
$Ecartes = @()

function Set-Aside([string]$Nom) {
    $g = $Groupes[$Nom]
    $list = Get-ChildItem $Src -Recurse -File | Where-Object {
        $f = $_
        ($g.fichiers | Where-Object { $f.FullName -like $_ }) -and -not ($g.garder -and $f.Name -match $g.garder)
    }
    foreach ($f in $list) {
        $to = Join-Path $Aside $f.FullName.Substring($Src.Length + 1)
        New-Item -ItemType Directory -Force -Path (Split-Path $to) | Out-Null
        Move-Item -Force $f.FullName $to
    }
    $script:Ecartes += $Nom
}

function Restore-Aside {
    if (-not (Test-Path $Aside)) { return }
    foreach ($f in @(Get-ChildItem $Aside -Recurse -File)) {
        $to = Join-Path $Src $f.FullName.Substring($Aside.Length + 1)
        New-Item -ItemType Directory -Force -Path (Split-Path $to) | Out-Null
        Move-Item -Force $f.FullName $to
    }
}

Restore-Aside # reste d'un cycle interrompu
if (-not $SkipBuild) {
    for ($essai = 1; $essai -le 4; $essai++) {
        $suffixe = if ($essai -gt 1) { "-$essai" } else { "" }
        $BuildLog = Join-Path $Out "compilation$suffixe.log"
        & $Build BestSlayerEditor Win64 Development "-Project=$Project" -WaitMutex 2>&1 | Tee-Object -FilePath $BuildLog
        $code = $LASTEXITCODE
        # cl.exe parle parfois français : « erreur C2065 »
        $errs = Select-String -Path $BuildLog -Pattern "(error|erreur) [A-Z]*\d+|: (fatal )?error|: erreur|Error:|unresolved external|externe non r" | ForEach-Object { $_.Line.Trim() } | Select-Object -Unique
        $errs | Set-Content -Encoding UTF8 (Join-Path $Out "compilation-erreurs$suffixe.txt")
        $sans = if ($Ecartes.Count) { " sans : " + ($Ecartes -join ", ") } else { "" }
        $Resume["compilation"] = $(if ($code -eq 0) { "verte" } else { "ROUGE ($(@($errs).Count) lignes d'erreur)" }) + $sans
        Push-Proofs "compilation $($Resume['compilation'])"
        if ($code -eq 0) { break }
        $errs | Select-Object -First 60
        $fautifs = @($Groupes.Keys | Where-Object { $Ecartes -notcontains $_ -and ($errs -match $Groupes[$_].motif) })
        if (-not $fautifs.Count -or $essai -eq 4) { Restore-Aside; exit 1 }
        foreach ($nom in $fautifs) { Set-Aside $nom }
    }
}

# --- 2. Tests ---------------------------------------------------------------------------------------------------------
$TestLog = Join-Path $Saved "tests-matin.log"
$Report = Join-Path $Saved "RapportTestsMatin"
Remove-Item -Recurse -Force $Report, $TestLog -ErrorAction SilentlyContinue
$done = Run-Limited $EditorCmd "`"$Project`" -ExecCmds=`"Automation RunTests BestSlayer.; Quit`" -unattended -NoLiveCoding -nullrhi `"-abslog=$TestLog`" `"-ReportExportPath=$Report`"" ([math]::Max((Left), 120))
$index = Join-Path $Report "index.json"
if (Test-Path $index) {
    $r = Get-Content $index -Raw -Encoding UTF8 | ConvertFrom-Json
    $Resume["tests"] = "{0} verts, {1} avec avertissement, {2} en echec" -f $r.succeeded, $r.succeededWithWarnings, $r.failed
    Copy-Item $index (Join-Path $Out "tests.json")
} else { $Resume["tests"] = "sans rapport (termine : $done, code $LastCode)" }
if (Test-Path $TestLog) {
    Select-String -Path $TestLog -Pattern "Error:|Result=\{Fail|Assertion failed|Unhandled Exception|Ensure condition" | ForEach-Object { $_.Line } | Set-Content -Encoding UTF8 (Join-Path $Out "tests-erreurs.txt")
}
Push-Proofs "tests $($Resume['tests'])"

# --- 3. Matériaux (personnages, zones, orbe, effets de coup) ------------------------------------------------------------
$ok = @()
$Scripts = @("setup_play_materials.py", "setup_materials.py", "setup_vfx_materials.py", "setup_aaa_materials.py")
$ScriptLimit = 150
if ($Retour) {
    # Tout ce que le cloud a changé sans le PC : modèles d'abord, matériaux ensuite (un réimport les remet à zéro)
    & powershell -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "prepare-models.ps1") 2>&1 | Tee-Object -FilePath (Join-Path $Saved "prepare-models.log")
    $CodeModeles = $LASTEXITCODE
    $ok += "prepare-models.ps1 : code $CodeModeles"
    if ($CodeModeles -ne 0) {
        $rates = Select-String -Path (Join-Path $Saved "prepare-models.log") -Pattern "paration en .+ pour :" | Select-Object -Last 1 | ForEach-Object { $_.Line }
        $Resume["modeles"] = "ROUGE : $(if ($rates) { $rates } else { "arret avant la fin, voir prepare-models.log" })"
        Write-Host $Resume["modeles"] -ForegroundColor Red
    } else { $Resume["modeles"] = "tous prepares" }
    Copy-Item (Join-Path $Saved "prepare-models.log") $Out -ErrorAction SilentlyContinue
    $Scripts = @("import_models.py") + $Scripts + @("import_audio.py", "arena\build_fonderie.py", "arena\hub\build_hub.py", "arena\radome\build_radome.py")
    $ScriptLimit = 3600
}
# Rapports d'un passage précédent : effacés, sinon un script planté montrerait l'ancien comme neuf (R29)
$Rapports = @("materiaux-modeles.json", "play_materials.json", "vfx_materials.json", "import-modeles.json", "import-audio.json", "arena-build.json", "hub-build.json", "radome-build.json")
foreach ($rapport in $Rapports) { Remove-Item -Force (Join-Path $Saved $rapport) -ErrorAction SilentlyContinue }
foreach ($script in $Scripts) {
    if ((Left) -lt 90) { break }
    $py = Join-Path $PSScriptRoot $script
    $pyLog = Join-Path $Saved ((Split-Path $script -Leaf) + ".log")
    $done = Run-Limited $EditorCmd "`"$Project`" -run=pythonscript `"-script=$py`" -AllowCommandletRendering -unattended -NoLiveCoding `"-abslog=$pyLog`"" $ScriptLimit
    $ok += "$script : $(if ($done) { "code $LastCode" } else { 'coupe' })"
}
$Resume["materiaux"] = $ok -join " ; "
$impReport = Join-Path $Saved "import-modeles.json"
if ($Retour -and (Test-Path $impReport)) {
    # Un modèle en échec n'arrête pas l'import : il est nommé ici, les autres sont neufs
    $manques = @((Get-Content $impReport -Raw -Encoding UTF8 | ConvertFrom-Json).errors | Where-Object { $_ })
    if ($manques.Count) { $Resume["modeles"] += " ; ROUGE, import en echec : " + ($manques -join " | ") }
} elseif ($Retour) { $Resume["modeles"] += " ; ROUGE : pas de rapport d'import" }
$matReport = Join-Path $Saved "materiaux-modeles.json"
if (Test-Path $matReport) {
    $gris = @((Get-Content $matReport -Raw -Encoding UTF8 | ConvertFrom-Json).errors)
    if ($gris.Count) { $Resume["materiaux"] += " ; SANS TEXTURE : " + ($gris -join " | ") }
} else { $Resume["materiaux"] += " ; ROUGE : pas de rapport des materiaux, setup_materials.py n'est pas alle au bout" }
$hubReport = Join-Path $Saved "hub-build.json"
if (Test-Path $hubReport) {
    $hub = Get-Content $hubReport -Raw -Encoding UTF8 | ConvertFrom-Json
    $manques = @($hub.errors | Where-Object { $_ })
    $Resume["hub"] = if ($manques.Count) { "ROUGE : " + ($manques -join " | ") } else { "$(@($hub.materials).Count) matieres pretes" }
} elseif ($Retour) { $Resume["hub"] = "ROUGE : pas de rapport, build_hub.py n'est pas alle au bout" }
Get-ChildItem $Saved -Include $Rapports -Recurse -Depth 0 -ErrorAction SilentlyContinue | Copy-Item -Destination $Out

# --- 4. Partie de contrôle : captures, mesures, animateurs actifs -------------------------------------------------------
if ((Left) -gt 60) {
    $PlayDir = Join-Path $Saved "PlayReport"
    Remove-Item -Recurse -Force $PlayDir -ErrorAction SilentlyContinue
    $PlayLog = Join-Path $Saved "partie-matin.log"
    foreach ($vfx in 1, 0) {
        $limit = [int]([math]::Min((Left) - 25, 300))
        $done = Run-Limited $Editor "`"$Project`" `"/Game/BestSlayer/Maps/L_Fonderie?game=/Script/BestSlayer.BSGameMode`" -game -windowed -ResX=1920 -ResY=1080 -NoLiveCoding -BSAutoPlay -BSAutoPlayKeepAlive -BSSeed=7 -BSAutoPlayTimeout=$limit `"-dpcvars=bs.Anim.Animators=$vfx,bs.Vfx.World=$vfx`" `"-abslog=$PlayLog`"" ($limit + 60)
        $Resume["effets"] = if ($vfx) { "effets et animateurs actifs" } else { "sans effets ni animateurs (premiere partie plantee)" }
        # Plantage (fini seul, code d'erreur, aucune mesure) : le journal est garde, puis une partie sans les nouveautes jamais vues
        $mesure = @(Get-ChildItem $PlayDir -Recurse -Include *.json -ErrorAction SilentlyContinue).Count
        if (-not $done -or $LastCode -eq 0 -or $mesure -or -not $vfx -or (Left) -lt 90) { break }
        if (Test-Path $PlayLog) { Get-Content $PlayLog -Tail 300 -Encoding UTF8 | Set-Content -Encoding UTF8 (Join-Path $Out "partie-plantage.txt") }
    }
    Get-ChildItem $PlayDir -Recurse -Include *.png, *.json -ErrorAction SilentlyContinue | Copy-Item -Destination $Out
    if (Test-Path $PlayLog) {
        Select-String -Path $PlayLog -Pattern "Error:|Ensure condition|Fatal|Partie de contr|absent" | Select-Object -First 80 | ForEach-Object { $_.Line } | Set-Content -Encoding UTF8 (Join-Path $Out "partie-erreurs.txt")
    }
    $Resume["partie"] = if ($done) { "finie, code $LastCode" } else { "coupee" }
    Push-Proofs "partie $($Resume['partie'])"
}

# --- 4 bis. Retour : partie complète, chaque héros puis chaque boss ------------------------------------------------------
if ($Retour) {
    # Réglages du joueur (aucun dpcvars) : ce passage doit montrer le jeu tel qu'il s'ouvre. Deux parties au Radôme.
    $Matchs = @(@("severe", "contremaitre", "fonderie"), @("demain_9", "crapaud", "fonderie"), @("breche", "grand_recycleur", "radome"), @("fantassin", "contremaitre", "radome"), @("fantassin", "crapaud", "fonderie"))
    $bilan = @()
    foreach ($m in $Matchs) {
        if ((Left) -lt 120) { break }
        $nom = "match-$($m[0])-$($m[1])-$($m[2])"
        $PlayDir = Join-Path $Saved "PlayReport"
        Remove-Item -Recurse -Force $PlayDir -ErrorAction SilentlyContinue
        $PlayLog = Join-Path $Saved "$nom.log"
        $done = Run-Limited $Editor "`"$Project`" `"/Game/BestSlayer/Maps/L_Fonderie?game=/Script/BestSlayer.BSMatchGameMode`" -game -windowed -ResX=1920 -ResY=1080 -NoLiveCoding -BSHero=$($m[0]) -BSBoss=$($m[1]) -BSMap=$($m[2]) -BSMode=tranche -BSSeed=12 -BSAutoPlay -BSAutoPlayKeepAlive -BSAutoPlayTimeout=300 `"-abslog=$PlayLog`"" 360
        $To = Join-Path $Out $nom
        New-Item -ItemType Directory -Force -Path $To | Out-Null
        Get-ChildItem $PlayDir -Recurse -Include *.png, *.json -ErrorAction SilentlyContinue | Copy-Item -Destination $To
        if (Test-Path $PlayLog) {
            Select-String -Path $PlayLog -Pattern "Error:|Ensure condition|Fatal|absent|non import|introuvable" | Select-Object -First 80 | ForEach-Object { $_.Line } | Set-Content -Encoding UTF8 (Join-Path $To "erreurs.txt")
        }
        $bilan += "$nom : $(if ($done) { "code $LastCode" } else { 'coupee a la limite' })"
        $Resume["parties completes"] = $bilan -join " ; "
        Push-Proofs $nom
    }
}

# --- 5. Sonde de l'arène ------------------------------------------------------------------------------------------------
if ((Left) -gt 60) {
    $ProbeDir = Join-Path $Saved "ArenaProbe"
    Remove-Item -Recurse -Force $ProbeDir -ErrorAction SilentlyContinue
    $ProbeLog = Join-Path $Saved "sonde-matin.log"
    $done = Run-Limited $Editor "`"$Project`" `"/Game/BestSlayer/Maps/L_Fonderie?game=/Script/BestSlayer.BSArenaProbeGameMode`" -game -BSNoMenu -windowed -ResX=1280 -ResY=720 -NoSound -NoLiveCoding `"-abslog=$ProbeLog`"" ([math]::Max((Left), 60))
    if (Test-Path $ProbeLog) {
        $lines = Select-String -Path $ProbeLog -Pattern "BS_ARENA_PROBE|Validation|du d.part" | ForEach-Object { $_.Line }
        $lines | Set-Content -Encoding UTF8 (Join-Path $Out "sonde.txt")
        $Resume["sonde"] = ($lines | Select-Object -Last 1)
    }
    Get-ChildItem $ProbeDir -Filter *.json -ErrorAction SilentlyContinue | Copy-Item -Destination $Out
}
Restore-Aside
Push-Proofs "fin du cycle"
Get-Content (Join-Path $Out "resume.json")
