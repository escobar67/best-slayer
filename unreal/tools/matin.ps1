# Cycle unique du matin (PC Windows allumé peu de temps) : tout s'enchaîne sans question, le plus utile d'abord, et
# chaque étape pousse ses preuves avant la suivante (le PC peut s'éteindre à tout moment).
#   1. compilation  2. tests BestSlayer.*  3. matériaux  4. partie de contrôle jusqu'au boss  5. sonde de l'arène
# Usage : powershell -ExecutionPolicy Bypass -File unreal\tools\matin.ps1 [-BudgetMinutes 10] [-ProofsDir <dossier>]
# Retour du PC après une longue absence : ajouter -Retour (sans contrainte de temps). En plus : modèles 3D préparés et
# réimportés, sons, cartes de la Fonderie, du Radôme et de la Cour refaites, puis une partie complète par héros et par boss, et le tour du hub.
# Anciens sons « ue_* » sans source : mis de côté dans Saved\anciens-sons, jamais supprimés. En dernier, le jeu empaqueté (livrer.ps1,
# -SansLivrer pour le sauter) : l'archive reste sur ce PC, seul son rapport part avec les preuves. Coupé en route : relancer la même commande.
# À lancer dans le worktree du fil d’intégration, sur le commit à vérifier, sans éditeur Unreal ouvert.
# Compilation rouge : le journal complet et les erreurs triées par fichier (compilation-erreurs.txt) sont poussés sur la branche des
# preuves, puis le script attend une correction sur -BrancheSuivie, l'avance et recompile en incrémental, -Tours fois au plus (8 avec
# -Retour, sinon 1). S'il n'y arrive pas, il repasse sur -BrancheSure et la compile : il reste un jeu lançable (code 1 quand même).
param(
    [string]$EngineDir = "",
    [double]$BudgetMinutes = 10,
    [string]$ProofsBranch = "claude/project-thread-4xk2a2-preuves",
    [string]$ProofsDir = "",
    [switch]$SkipBuild,
    [switch]$Retour,
    [switch]$SansLivrer,
    [int]$Tours = 1,
    [double]$AttenteMinutes = 45,
    [string]$BrancheSuivie = "claude/project-thread-4xk2a2-cloud",
    [string]$BrancheSure = "claude/project-thread-4xk2a2"
)
if ($Retour -and -not $PSBoundParameters.ContainsKey("Tours")) { $Tours = 8 }
if ($Retour -and -not $PSBoundParameters.ContainsKey("BudgetMinutes")) { $BudgetMinutes = 600 }
$ErrorActionPreference = "Continue"
# Sortie de Python lue par un tube : en ANSI sur Windows, un seul caractère inconnu arrêterait le script
$env:PYTHONIOENCODING = ":backslashreplace"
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
    $envoi = if ($LASTEXITCODE -eq 0) { "preuves poussees" } else { "ORANGE, preuves gardees dans $Out mais pas envoyees (reseau ?)" }
    Write-Host ("[{0:n0} s] {1} : {2}" -f $Clock.Elapsed.TotalSeconds, $What, $envoi)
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
# Tout le module compile ensemble : ses dossiers dépendent les uns des autres, aucun ne peut être écarté.
$Src = Join-Path $Root "unreal\BestSlayer\Source\BestSlayer"
$Aside = Join-Path $Saved "ecartes"
function Restore-Aside {
    if (-not (Test-Path $Aside)) { return }
    foreach ($f in @(Get-ChildItem $Aside -Recurse -File)) {
        $to = Join-Path $Src $f.FullName.Substring($Aside.Length + 1)
        New-Item -ItemType Directory -Force -Path (Split-Path $to) | Out-Null
        Move-Item -Force $f.FullName $to
    }
}

Restore-Aside # reste d'un cycle interrompu

# Erreurs du journal, les fichiers les plus fautifs d'abord ; une même erreur vue par plusieurs unités ne compte qu'une fois
function Get-BuildErrors([string]$Log) {
    # cl.exe parle parfois français : « erreur C2065 »
    $lines = Select-String -Path $Log -Pattern "(error|erreur)( fatale)? [A-Z]+\d+|: (fatal )?error|: erreur|Error:|unresolved external|externe non r" |
        ForEach-Object { $_.Line.Trim() } | Select-Object -Unique
    $lines | ForEach-Object {
        $fichier = "(sans fichier : UHT, edition de liens, outils)"
        if ($_ -match "([^\\/:*?""<>|\s]+\.(cpp|h|inl|cs))\s*\(\d+") { $fichier = $Matches[1] }
        [pscustomobject]@{ Fichier = $fichier; Ligne = $_ }
    } | Group-Object Fichier | Sort-Object -Property @{ Expression = "Count"; Descending = $true }, Name
}

# Compile une fois et pousse le résultat ; $true si c'est vert
function Invoke-Compilation([string]$Suffixe) {
    $log = Join-Path $Out "compilation$Suffixe.log"
    & $Build BestSlayerEditor Win64 Development "-Project=$Project" -WaitMutex 2>&1 | Tee-Object -FilePath $log | Out-Host
    $vert = $LASTEXITCODE -eq 0
    $groupes = @(if (-not $vert) { Get-BuildErrors $log })
    $total = ($groupes | Measure-Object Count -Sum).Sum
    $texte = @($groupes | ForEach-Object { "== {0} ({1})" -f $_.Name, $_.Count; $_.Group | ForEach-Object { "   " + $_.Ligne }; "" })
    $texte | Set-Content -Encoding UTF8 (Join-Path $Out "compilation-erreurs$Suffixe.txt")
    $script:Bilan = if ($vert) { "verte" } else { "ROUGE ($([int]$total) erreurs, $($groupes.Count) fichiers)" }
    if (-not $vert) { $texte | Select-Object -First 80 | Out-Host }
    return $vert
}

# Attend un commit de plus sur la branche suivie et l'applique ; $false si rien n'arrive à temps ou s'il ne s'applique pas
function Wait-Correction {
    $fin = $Clock.Elapsed.TotalSeconds + [math]::Min($AttenteMinutes * 60, (Left))
    Write-Host "En attente d'une correction sur $BrancheSuivie..." -ForegroundColor Yellow
    while ($Clock.Elapsed.TotalSeconds -lt $fin) {
        git -C $Root fetch -q origin $BrancheSuivie
        if ($LASTEXITCODE -eq 0) {
            $neuf = (git -C $Root rev-parse FETCH_HEAD)
            git -C $Root merge-base --is-ancestor $neuf HEAD
            if ($LASTEXITCODE -ne 0) {
                git -C $Root merge -q --ff-only $neuf 2>&1 | Out-Host
                if ($LASTEXITCODE -ne 0) { Write-Host "Correction $neuf refusee par git (fichiers modifies ici ?)" -ForegroundColor Red; return $false }
                $script:Commit = (git -C $Root rev-parse --short=8 HEAD)
                $Resume["commit"] = $Commit
                return $true
            }
        }
        Start-Sleep -Seconds 20
    }
    return $false
}

if (-not $SkipBuild) {
    $vert = $false
    for ($tour = 1; $tour -le $Tours; $tour++) {
        if ($tour -gt 1 -and -not (Wait-Correction)) { break }
        $vert = Invoke-Compilation $(if ($tour -gt 1) { "-$tour" } else { "" })
        $Resume["compilation"] = "$Bilan, tour $tour"
        Push-Proofs "compilation $($Resume['compilation'])"
        if ($vert) { break }
    }
    if (-not $vert) {
        # Point d'arrêt : le dernier état vert sur ce PC redevient le jeu lançable
        git -C $Root fetch -q origin $BrancheSure
        if ($LASTEXITCODE -eq 0) { git -C $Root checkout -q --detach FETCH_HEAD 2>&1 | Out-Host }
        if ($LASTEXITCODE -ne 0) {
            $Resume["repli"] = "IMPOSSIBLE : git refuse de passer sur $BrancheSure"
        } else {
            $repris = (git -C $Root rev-parse --short=8 HEAD)
            $null = Invoke-Compilation "-repli"
            $Resume["repli"] = "$BrancheSure ($repris) : $Bilan"
        }
        Push-Proofs "repli $($Resume['repli'])"
        Write-Host "Repli : $($Resume['repli'])" -ForegroundColor Yellow
        Write-Host "Pour reprendre la version en cours : git -C `"$Root`" checkout --detach origin/$BrancheSuivie"
        exit 1
    }
}

# --- 2. Tests ---------------------------------------------------------------------------------------------------------
$TestLog = Join-Path $Saved "tests-matin.log"
$Report = Join-Path $Saved "RapportTestsMatin"
Remove-Item -Recurse -Force $Report, $TestLog -ErrorAction SilentlyContinue
$done = Run-Limited $EditorCmd "`"$Project`" -ExecCmds=`"Automation RunTests BestSlayer.; Quit`" -BSSansReglages -unattended -NoLiveCoding -nullrhi `"-abslog=$TestLog`" `"-ReportExportPath=$Report`"" ([math]::Max((Left), 120))
$index = Join-Path $Report "index.json"
if (Test-Path $index) {
    $r = Get-Content $index -Raw -Encoding UTF8 | ConvertFrom-Json
    $couleur = if ($r.failed -or -not ($r.succeeded + $r.succeededWithWarnings)) { "ROUGE, " } elseif ($r.succeededWithWarnings) { "ORANGE, " } else { "" }
    $Resume["tests"] = "{0}{1} verts, {2} avec avertissement, {3} en echec" -f $couleur, $r.succeeded, $r.succeededWithWarnings, $r.failed
    Copy-Item $index (Join-Path $Out "tests.json")
} else { $Resume["tests"] = "ROUGE : sans rapport (termine : $done, code $LastCode)" }
if (Test-Path $TestLog) {
    Select-String -Path $TestLog -Pattern "Error:|Result=\{Fail|Assertion failed|Unhandled Exception|Ensure condition" | ForEach-Object { $_.Line } | Set-Content -Encoding UTF8 (Join-Path $Out "tests-erreurs.txt")
}
Push-Proofs "tests $($Resume['tests'])"

# --- 3. Matériaux (personnages, zones, orbe, effets de coup) ------------------------------------------------------------
$ok = @()
$Scripts = @("setup_play_materials.py", "setup_materials.py", "setup_vfx_materials.py", "setup_aaa_materials.py", "setup_portal_materials.py")
$ScriptLimit = 900   # setup_materials.py compile dix maîtres et importe une trentaine d'images au premier passage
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
    $Scripts = @("import_models.py") + $Scripts + @("import_audio.py", "arena\build_fonderie.py", "arena\hub\build_hub.py", "arena\radome\build_radome.py", "arena\cour\build_cour.py")
    $ScriptLimit = 3600
}
# Un son importé dont la source n'existe plus se jouerait encore : le jeu cherche ses variantes par leur nom. Déplacé, pas supprimé.
function Move-AnciensSons {
    $importes = Join-Path (Split-Path $Project) "Content\BestSlayer\Audio\sfx"
    if (-not (Test-Path $importes)) { return "aucun son importe" }
    $sources = @{}
    foreach ($dossier in @((Join-Path (Split-Path $Project) "Audio\sfx"), (Join-Path $Root "assets\audio\sfx"))) {
        Get-ChildItem $dossier -File -ErrorAction SilentlyContinue | Where-Object { @(".wav", ".ogg", ".mp3") -contains $_.Extension } | ForEach-Object { $sources[$_.BaseName] = $true }
    }
    # Sans aucune source lue, tout semblerait ancien : on ne touche a rien
    if (-not $sources.Count) { return "ROUGE : sources des sons introuvables, rien deplace" }
    $vieux = @(Get-ChildItem $importes -Filter "ue_*.uasset" -File | Where-Object { -not $sources.ContainsKey($_.BaseName) })
    if (-not $vieux.Count) { return "aucun a deplacer" }
    $cote = Join-Path $Saved "anciens-sons\$Stamp"
    New-Item -ItemType Directory -Force -Path $cote | Out-Null
    $vieux | Move-Item -Destination $cote -Force -ErrorAction SilentlyContinue
    $restes = @($vieux | Where-Object { Test-Path $_.FullName } | ForEach-Object { $_.BaseName })
    if ($restes.Count) { return "ROUGE, encore en place : " + ($restes -join ", ") }
    return "$($vieux.Count) deplace(s) dans Saved\anciens-sons\$Stamp : " + (($vieux | ForEach-Object { $_.BaseName }) -join ", ")
}
if ($Retour) { $Resume["anciens sons"] = Move-AnciensSons }
# Rapports d'un passage précédent : effacés, sinon un script planté montrerait l'ancien comme neuf (R29)
$Rapports = @("materiaux-modeles.json", "play_materials.json", "vfx_materials.json", "aaa_materials.json", "portal_materials.json", "import-modeles.json", "import-audio.json", "arena-build.json", "hub-build.json", "radome-build.json", "cour-build.json")
foreach ($rapport in $Rapports) { Remove-Item -Force (Join-Path $Saved $rapport) -ErrorAction SilentlyContinue }
foreach ($script in $Scripts) {
    if ((Left) -lt 90) { break }
    $py = Join-Path $PSScriptRoot $script
    $pyLog = Join-Path $Saved ((Split-Path $script -Leaf) + ".log")
    $done = Run-Limited $EditorCmd "`"$Project`" -run=pythonscript `"-script=$py`" -AllowCommandletRendering -unattended -NoLiveCoding `"-abslog=$pyLog`"" $ScriptLimit
    $ok += "$script : $(if (-not $done) { 'ROUGE, coupe a la limite' } elseif ($LastCode) { "ORANGE, code $LastCode" } else { 'code 0' })"
}
if ($Scripts | Where-Object { ($ok -join " ") -notlike "*$_ :*" }) { $ok += "ORANGE, la suite pas lancee : temps epuise" }
$Resume["materiaux"] = $ok -join " ; "
$impReport = Join-Path $Saved "import-modeles.json"
if ($Retour -and (Test-Path $impReport)) {
    # Un modèle en échec n'arrête pas l'import : il est nommé ici, les autres sont neufs
    $manques = @((Get-Content $impReport -Raw -Encoding UTF8 | ConvertFrom-Json).errors | Where-Object { $_ })
    if ($manques.Count) { $Resume["modeles"] += " ; ROUGE, import en echec : " + ($manques -join " | ") }
} elseif ($Retour) { $Resume["modeles"] += " ; ROUGE : pas de rapport d'import" }
$matReport = Join-Path $Saved "materiaux-modeles.json"
if (Test-Path $matReport) {
    $mat = Get-Content $matReport -Raw -Encoding UTF8 | ConvertFrom-Json
    $gris = @($mat.errors | Where-Object { $_ })
    $doutes = @($mat.warnings | Where-Object { $_ })
    if ($doutes.Count) { $Resume["matieres des modeles"] = "ORANGE, $($doutes.Count) avertissement(s) : " + (($doutes | Select-Object -First 8) -join " | ") }
    if ($gris.Count) { $Resume["materiaux"] += " ; ROUGE, SANS TEXTURE : " + ($gris -join " | ") }
} else { $Resume["materiaux"] += " ; ROUGE : pas de rapport des materiaux, setup_materials.py n'est pas alle au bout" }
# Matieres des effets et planches de flammes : sans elles, le jeu revient a des formes simples sans le dire
foreach ($d in @(@("aaa_materials.json", "matieres des effets", "setup_aaa_materials.py"), @("play_materials.json", "matieres de jeu", "setup_play_materials.py"), @("vfx_materials.json", "matieres des coups", "setup_vfx_materials.py"), @("portal_materials.json", "portails", "setup_portal_materials.py"))) {
    $rapportMat = Join-Path $Saved $d[0]
    if (Test-Path $rapportMat) {
        $manques = @((Get-Content $rapportMat -Raw -Encoding UTF8 | ConvertFrom-Json).errors | Where-Object { $_ -and $_ -notmatch "\(facultatif\)" })
        if ($manques.Count) { $Resume[$d[1]] = "ROUGE, $($manques.Count) erreur(s) : " + (($manques | Select-Object -First 8) -join " | ") }
    } elseif ($Scripts -contains $d[2]) { $Resume[$d[1]] = "ROUGE : pas de rapport, $($d[2]) n'est pas alle au bout" }
}
$sonReport = Join-Path $Saved "import-audio.json"
if ($Retour -and (Test-Path $sonReport)) {
    $son = Get-Content $sonReport -Raw -Encoding UTF8 | ConvertFrom-Json
    $rates = @($son.failed | Where-Object { $_ } | ForEach-Object { $_.file })
    $absents = @($son.missing_for_audio_json | Where-Object { $_ })
    $Resume["sons"] = if ($rates.Count -or $absents.Count) { "ROUGE, $($rates.Count) en echec, $($absents.Count) absent(s) : " + ((($rates + $absents) | Select-Object -First 8) -join " | ") } else { "$(@($son.imported).Count) importes" }
} elseif ($Retour) { $Resume["sons"] = "ROUGE : pas de rapport, import_audio.py n'est pas alle au bout" }
$hubReport = Join-Path $Saved "hub-build.json"
if (Test-Path $hubReport) {
    $hub = Get-Content $hubReport -Raw -Encoding UTF8 | ConvertFrom-Json
    $manques = @($hub.errors | Where-Object { $_ })
    $Resume["hub"] = if ($manques.Count) { "ROUGE : " + ($manques -join " | ") } else { "$(@($hub.materials).Count) matieres pretes" }
} elseif ($Retour) { $Resume["hub"] = "ROUGE : pas de rapport, build_hub.py n'est pas alle au bout" }
# Décors : un échec de matière ou de module s'affiche ROUGE, jamais comme un succès (R39)
foreach ($d in @(@("arena-build.json", "fonderie", "arena\build_fonderie.py"), @("radome-build.json", "radome", "arena\radome\build_radome.py"), @("cour-build.json", "cour", "arena\cour\build_cour.py"))) {
    if ($Scripts -notcontains $d[2]) { continue }
    $rapportDecor = Join-Path $Saved $d[0]
    if (Test-Path $rapportDecor) {
        $rates = @((Get-Content $rapportDecor -Raw -Encoding UTF8 | ConvertFrom-Json).errors | Where-Object { $_ })
        $Resume["decor $($d[1])"] = if ($rates.Count) { "ROUGE, $($rates.Count) erreur(s) : " + (($rates | Select-Object -First 8) -join " | ") } else { "construit sans erreur" }
    } else { $Resume["decor $($d[1])"] = "ROUGE : pas de rapport, $($d[2]) n'est pas alle au bout" }
}
if (-not (Test-Path (Join-Path (Split-Path $Project) "Content\BestSlayer\Arena\Fonderie\Kit\SM_Fonderie_sol.uasset"))) {
    $Resume["decor fonderie"] = "$($Resume['decor fonderie']) ; ORANGE, ANCIEN DECOR : nouveau decor pas importe, relancer matin.ps1 -Retour".TrimStart(" ;")
}
Get-ChildItem $Saved -Include $Rapports -Recurse -Depth 0 -ErrorAction SilentlyContinue | Copy-Item -Destination $Out
# Les tests de l'étape 2 passent avant l'import : les étoffes se vérifient sur les corps qui viennent d'arriver
if ($Retour -and (Left) -gt 120) {
    $EtoffeLog = Join-Path $Saved "tests-etoffes.log"
    $EtoffeReport = Join-Path $Saved "RapportTestsEtoffes"
    Remove-Item -Recurse -Force $EtoffeReport, $EtoffeLog -ErrorAction SilentlyContinue
    $done = Run-Limited $EditorCmd "`"$Project`" -ExecCmds=`"Automation RunTests BestSlayer.HeroCloth.World; Quit`" -unattended -NoLiveCoding -nullrhi `"-abslog=$EtoffeLog`" `"-ReportExportPath=$EtoffeReport`"" 600
    $index = Join-Path $EtoffeReport "index.json"
    if (Test-Path $index) {
        $r = Get-Content $index -Raw -Encoding UTF8 | ConvertFrom-Json
        $Resume["etoffes"] = if ($r.failed) { "ROUGE, voir tests-etoffes.json" } elseif ($r.succeededWithWarnings) { "ORANGE, avertissement dans tests-etoffes.json" } elseif ($r.succeeded) { "vertes" } else { "ROUGE : aucun test trouve" }
        Copy-Item $index (Join-Path $Out "tests-etoffes.json")
    } else { $Resume["etoffes"] = "ROUGE : pas de rapport (termine : $done, code $LastCode)" }
}
if ($Retour) { Push-Proofs "imports et decors" }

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
    $Resume["partie"] = if (-not $done) { "ROUGE : coupee a la limite" } elseif ($LastCode) { "ROUGE : arretee, code $LastCode" } else { "finie, code 0" }
    if ($Resume["effets"] -like "sans effets*") { $Resume["effets"] = "ROUGE : " + $Resume["effets"] }
    Push-Proofs "partie $($Resume['partie'])"
}

# --- 4 bis. Retour : partie complète, chaque héros puis chaque boss ------------------------------------------------------
if ($Retour) {
    # Réglages du joueur (aucun dpcvars) : ce passage doit montrer le jeu tel qu'il s'ouvre. Chaque boss une fois au moins ; Radôme, Cour de nuit et Cour de jour compris.
    $Matchs = @(@("severe", "contremaitre", "fonderie"), @("demain_9", "crapaud", "fonderie"), @("breche", "grand_recycleur", "radome"), @("fantassin", "astrarique", "radome"), @("fantassin", "crapaud", "fonderie"), @("severe", "contremaitre", "cour"), @("demain_9", "crapaud", "cour_jour"))
    $bilan = @()
    # Quatre boss tout de suite (vague 1, héros plus fort) : leur combat, leur mort et la chute du corps tiennent dans la limite
    $Directs = @(@("severe", "contremaitre", "fonderie"), @("demain_9", "crapaud", "fonderie"), @("breche", "grand_recycleur", "radome"), @("fantassin", "astrarique", "cour"))
    foreach ($m in @($Directs | ForEach-Object { , ($_ + "direct") }) + $Matchs) {
        if ((Left) -lt 120) { break }
        $nom = "match-$($m[0])-$($m[1])-$($m[2])$(if ($m[3]) { '-direct' })"
        $aide = if ($m[3]) { "-BSFinalWave=1 -BSAutoPlayPower=4" } else { "" }
        $PlayDir = Join-Path $Saved "PlayReport"
        Remove-Item -Recurse -Force $PlayDir -ErrorAction SilentlyContinue
        $PlayLog = Join-Path $Saved "$nom.log"
        $done = Run-Limited $Editor "`"$Project`" `"/Game/BestSlayer/Maps/L_Fonderie?game=/Script/BestSlayer.BSMatchGameMode`" -game -windowed -ResX=1920 -ResY=1080 -NoLiveCoding -BSHero=$($m[0]) -BSBoss=$($m[1]) -BSMap=$($m[2]) -BSMode=tranche -BSSeed=12 -BSAutoPlay -BSAutoPlayKeepAlive $aide -BSAutoPlayTimeout=420 `"-abslog=$PlayLog`"" 480
        $To = Join-Path $Out $nom
        New-Item -ItemType Directory -Force -Path $To | Out-Null
        Get-ChildItem $PlayDir -Recurse -Include *.png, *.json -ErrorAction SilentlyContinue | Copy-Item -Destination $To
        if (Test-Path $PlayLog) {
            Select-String -Path $PlayLog -Pattern "Error:|Ensure condition|Fatal|absent|non import|introuvable" | Select-Object -First 80 | ForEach-Object { $_.Line } | Set-Content -Encoding UTF8 (Join-Path $To "erreurs.txt")
        }
        $bilan += "$nom : $(if (-not $done) { 'ROUGE, coupee a la limite' } elseif ($LastCode) { "ROUGE, code $LastCode" } else { 'code 0' })"
        $Resume["parties completes"] = $bilan -join " ; "
        Push-Proofs $nom
    }
}

# --- 4 ter. Retour : tour du hub (forge, mannequin, armurerie, départ), captures et temps d'image sans limite de cadence -----------------
if ($Retour -and (Left) -le 60) { $Resume["tour du hub"] = "ORANGE, pas lance, temps epuise" }
elseif ($Retour) {
    $HubDir = Join-Path $Saved "HubTour"
    Remove-Item -Recurse -Force $HubDir -ErrorAction SilentlyContinue
    $HubLog = Join-Path $Saved "tour-hub.log"
    $done = Run-Limited $Editor "`"$Project`" `"/Game/BestSlayer/Maps/L_Fonderie?game=/Script/BestSlayer.BSMenuHubGameMode?BSHero=fantassin`" -game -BSNoMenu -BSHubTour -windowed -ResX=1920 -ResY=1080 -NoLiveCoding `"-abslog=$HubLog`"" 660
    $To = Join-Path $Out "hub"
    New-Item -ItemType Directory -Force -Path $To | Out-Null
    Get-ChildItem $HubDir -Include *.png, *.json -Recurse -ErrorAction SilentlyContinue | Copy-Item -Destination $To
    if (Test-Path $HubLog) {
        Select-String -Path $HubLog -Pattern "Error:|Ensure condition|Fatal|absent|non import|introuvable" | Select-Object -First 80 | ForEach-Object { $_.Line } | Set-Content -Encoding UTF8 (Join-Path $To "erreurs.txt")
    }
    $HubReport = Join-Path $HubDir "hub_report.json"
    if (Test-Path $HubReport) {
        $tour = Get-Content $HubReport -Raw -Encoding UTF8 | ConvertFrom-Json
        $vues = $tour.vues
        $images = @(Get-ChildItem $HubDir -Filter *.png -ErrorAction SilentlyContinue).Count
        $attendu = @($vues.PSObject.Properties).Count
        $Resume["tour du hub"] = $(if ($images -lt $attendu) { "ROUGE, $images capture(s) sur $attendu ; " } else { "$images captures ; " }) + (($vues.PSObject.Properties | ForEach-Object { "$($_.Name) $([math]::Round($_.Value.ms_moyenne, 1)) ms" }) -join ", ") + " ; en $($tour.largeur)x$($tour.hauteur)"
        if ($tour.shaders_en_retard) { $Resume["tour du hub"] += " ; ORANGE, shaders encore en cours, images et temps a refaire" }
        if (-not $done) { $Resume["tour du hub"] += " ; ORANGE, coupe a la limite en quittant" } elseif ($LastCode -ne 0) { $Resume["tour du hub"] += " ; ROUGE, sortie en code $LastCode" }
    } else { $Resume["tour du hub"] = "ROUGE : pas de rapport, $(if ($done) { "code $LastCode" } else { 'coupe a la limite' })" }
    Push-Proofs "tour du hub"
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
    }
    $verdict = Select-String -Path $ProbeLog -Pattern "BS_ARENA_PROBE" -ErrorAction SilentlyContinue | Select-Object -Last 1 | ForEach-Object { $_.Line }
    $Resume["sonde"] = if (-not $done) { "ROUGE : coupee a la limite" } elseif ($LastCode) { "ROUGE : arretee, code $LastCode" } elseif (-not $verdict) { "ROUGE : pas de resultat, voir sonde-matin.log" } elseif ($verdict -match "ECHEC") { "ROUGE : $verdict" } else { $verdict }
    Get-ChildItem $ProbeDir -Filter *.json -ErrorAction SilentlyContinue | Copy-Item -Destination $Out
}
Push-Proofs "fin du cycle"

# --- 6. Retour : jeu empaqueté comme pour un testeur, toutes les autres preuves déjà poussées ----------------------------------------------
if ($Retour -and -not $SansLivrer) {
    if ((Left) -lt 3600) { $Resume["livraison"] = "ORANGE, pas lancee, moins d'une heure restante" }
    else {
        Write-Host "Derniere etape : le jeu s'empaquete puis s'essaie seul. Ne pas toucher au PC pendant qu'il joue." -ForegroundColor Yellow
        $Livraison = Join-Path (Split-Path $Project) "Livraison\$Stamp-$Commit"
        New-Item -ItemType Directory -Force -Path $Livraison | Out-Null
        $done = Run-Limited "powershell.exe" "-ExecutionPolicy Bypass -File `"$(Join-Path $PSScriptRoot "livrer.ps1")`" -MoteurDir `"$($EngineDir.TrimEnd('\'))`" -Dossier `"$Livraison`"" ((Left) - 120)
        $To = Join-Path $Out "livraison"
        New-Item -ItemType Directory -Force -Path $To | Out-Null
        Get-ChildItem $Livraison -File -ErrorAction SilentlyContinue | Where-Object { @("rapport.txt", "rapport.json") -contains $_.Name } | Copy-Item -Destination $To
        # Les fins de journaux suffisent pour corriger ; l'archive, trop lourde, reste ici
        Get-ChildItem $Livraison -Filter *.log -File -ErrorAction SilentlyContinue | ForEach-Object { Get-Content $_.FullName -Tail 300 | Set-Content -Encoding UTF8 (Join-Path $To "$($_.BaseName)-fin.txt") }
        $Resume["livraison"] = if (-not $done) { "ROUGE : coupee a la limite" } elseif ($LastCode -eq 0) { "livrable, archive dans $Livraison" } elseif ($LastCode -eq 2) { "ROUGE : outil manquant, voir livraison\rapport.txt" } else { "ROUGE : voir livraison\rapport.txt" }
    }
    Push-Proofs "livraison"
}
Get-Content (Join-Path $Out "resume.json") -Encoding UTF8
# Le bilan en clair, en dernier à l'écran : seulement ce qui demande une suite
$rouges = @($Resume.Keys | Where-Object { "$($Resume[$_])" -cmatch "ROUGE" })
$oranges = @($Resume.Keys | Where-Object { "$($Resume[$_])" -cmatch "ORANGE|pas lanc" -and $rouges -notcontains $_ })
Write-Host ""
foreach ($cle in $rouges) { Write-Host "ROUGE   $cle : $($Resume[$cle])" -ForegroundColor Red }
foreach ($cle in $oranges) { Write-Host "ORANGE  $cle : $($Resume[$cle])" -ForegroundColor Yellow }
if ($rouges.Count) { Write-Host "Bilan : $($rouges.Count) ROUGE, $($oranges.Count) ORANGE. Rien n'est perdu : la meme commande reprend tout." -ForegroundColor Red }
elseif ($oranges.Count) { Write-Host "Bilan : aucun ROUGE, $($oranges.Count) ORANGE a relire." -ForegroundColor Yellow }
else { Write-Host "Bilan : tout est vert." -ForegroundColor Green }
