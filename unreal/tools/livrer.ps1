# Fabrique le jeu qu'un testeur lance sur une machine vierge : une commande, un .zip, un rapport. Ne publie rien, n'envoie rien.
#   powershell -ExecutionPolicy Bypass -File unreal\tools\livrer.ps1
# Étapes : 1 contrôle  2 fichiers embarqués  3 compilation, cuisson, empaquetage  4 contenu relu  5 licences et mode d'emploi
#          6 essais du jeu empaqueté, copié hors du dépôt : trois parties jouées seules, puis une ouverture comme chez un joueur
#          7 archive  8 rapport
# Sorties : unreal\BestSlayer\Livraison\<date>-<commit>\ : BestSlayer-<commit>.zip, rapport.json, rapport.txt, journaux, captures.
# Code de retour : 0 livrable, 1 une étape a échoué (rapport.txt dit laquelle et pourquoi), 2 outil manquant.
#   -Configuration Development   jeu avec journal et console, pour chercher un défaut (Shipping par défaut)
#   -SansJouer                   saute les parties d'essai : l'archive est marquée « non essayée »
#   -SansCompiler                reprend les binaires déjà compilés
#   -MoteurDir <dossier>         Unreal 5.9 ailleurs qu'à l'endroit habituel
param(
    [ValidateSet("Shipping", "Development")][string]$Configuration = "Shipping",
    [string]$MoteurDir = "",
    [string]$Dossier = "",
    [int]$EssaiSecondes = 240,
    [switch]$SansJouer,
    [switch]$SansCompiler
)
$ErrorActionPreference = "Continue"
# Sortie de Python lue par un tube : en ANSI sur Windows, un seul caractère inconnu arrêterait le script
$env:PYTHONIOENCODING = ":backslashreplace"
$Clock = [System.Diagnostics.Stopwatch]::StartNew()
$Root = (Resolve-Path (Join-Path $PSScriptRoot "../..")).Path
$ProjectDir = Join-Path $Root "unreal/BestSlayer"
$Project = Join-Path $ProjectDir "BestSlayer.uproject"
$Outil = Join-Path $PSScriptRoot "embarquer.py"
$Commit = (git -C $Root rev-parse --short=8 HEAD)
$Sale = [bool](git -C $Root status --porcelain -- unreal assets)
$Stamp = Get-Date -Format "yyyy-MM-dd-HHmm"
if (-not $Dossier) { $Dossier = Join-Path $ProjectDir "Livraison/$Stamp-$Commit" }
New-Item -ItemType Directory -Force -Path $Dossier | Out-Null
$Dossier = (Resolve-Path $Dossier).Path

if (-not $MoteurDir) {
    $candidats = @()
    if ($env:USERPROFILE) { $candidats += (Join-Path $env:USERPROFILE "Epic Games/UE_5.9") }
    $candidats += "C:/Program Files/Epic Games/UE_5.9"
    $MoteurDir = $candidats | Where-Object { Test-Path (Join-Path $_ "Engine/Build/Build.version") } | Select-Object -First 1
}
if (-not $MoteurDir -or -not (Test-Path $MoteurDir)) { Write-Host "Unreal 5.9 introuvable : -MoteurDir <dossier>"; exit 2 }
$Uat = Join-Path $MoteurDir "Engine/Build/BatchFiles/RunUAT.bat"
$EditorCmd = Join-Path $MoteurDir "Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
$Python = Join-Path $MoteurDir "Engine/Binaries/ThirdParty/Python3/Win64/python.exe"
if (-not (Test-Path $Python)) { $Python = "python" }

$Rapport = [ordered]@{ commit = $Commit; modifie_depuis_le_commit = $Sale; configuration = $Configuration; debut = $Stamp; resultat = "en cours"; etapes = [ordered]@{} }

function Save-Rapport {
    $Rapport["secondes"] = [int]$Clock.Elapsed.TotalSeconds
    $Rapport | ConvertTo-Json -Depth 8 | Set-Content -Encoding UTF8 (Join-Path $Dossier "rapport.json")
    $texte = @("BEST SLAYER, livraison $Commit ($Configuration)", "Résultat : $($Rapport['resultat'])")
    if ($Sale) { $texte += "Attention : des fichiers étaient modifiés depuis ce commit." }
    $texte += ""
    foreach ($e in $Rapport["etapes"].GetEnumerator()) { $texte += "- $($e.Key) : $($e.Value)" }
    if ($Rapport.Contains("parties")) { $texte += ""; $texte += "Parties d'essai :"; foreach ($p in $Rapport["parties"]) { $texte += "- $($p.nom) : $($p.verdict) ($($p.detail))" } }
    if ($Rapport.Contains("archive")) { $texte += ""; $texte += "Archive : $($Rapport['archive'])"; $texte += "Taille : $($Rapport['archive_mo']) Mo"; $texte += "SHA-256 : $($Rapport['sha256'])" }
    $texte | Set-Content -Encoding UTF8 (Join-Path $Dossier "rapport.txt")
}

function Note-Etape([string]$Nom, [string]$Etat) {
    $Rapport["etapes"][$Nom] = $Etat
    Write-Host ("[{0:n0} s] {1} : {2}" -f $Clock.Elapsed.TotalSeconds, $Nom, $Etat)
    Save-Rapport
}

# Le dossier embarqué ne vit que le temps d'empaqueter : effacé dans tous les cas, sinon l'éditeur le verrait comme du contenu
function Clear-Embarque { & $Python -B $Outil --nettoyer 2>&1 | Out-Null }

function Stop-Livraison([string]$Nom, [string]$Pourquoi) {
    $Rapport["resultat"] = "ÉCHEC à l'étape « $Nom »"
    Note-Etape $Nom "ÉCHEC, $Pourquoi"
    Clear-Embarque
    Write-Host "Rapport : $(Join-Path $Dossier 'rapport.txt')" -ForegroundColor Red
    exit 1
}

# Lance un outil, garde tout son journal, rend son code
function Invoke-Outil([string]$Journal, [string]$Exe, [string[]]$Arguments) {
    & $Exe @Arguments 2>&1 | ForEach-Object { "$_" } | Tee-Object -FilePath (Join-Path $Dossier $Journal) | Out-Host
    return $LASTEXITCODE
}

function Get-Erreurs([string]$Journal, [int]$Combien = 5) {
    $lignes = @(Select-String -Path (Join-Path $Dossier $Journal) -Pattern "^ERREUR|^ABSENT VITAL|Error:|(fatal )?error [A-Z]+\d+|: erreur" -ErrorAction SilentlyContinue | ForEach-Object { $_.Line.Trim() } | Select-Object -Unique -First $Combien)
    if ($lignes.Count) { return ($lignes -join " | ") }
    return "voir $Journal"
}

# --- 1. Contrôle ------------------------------------------------------------------------------------------------------
$code = Invoke-Outil "1-controle.log" $Python @("-B", (Join-Path $PSScriptRoot "check_embarque.py"))
if ($code -ne 0) { Stop-Livraison "contrôle" (Get-Erreurs "1-controle.log") }
Note-Etape "contrôle" "tout fichier lu et tout asset nommé est prévu dans le jeu"

# --- 2. Fichiers embarqués --------------------------------------------------------------------------------------------
$code = Invoke-Outil "2-embarque.log" $Python @("-B", $Outil)
if ($code -ne 0) { Stop-Livraison "fichiers embarqués" ("lancer d'abord matin.ps1 -Retour, qui importe modèles, sons et décors. " + (Get-Erreurs "2-embarque.log")) }
$absents = @(Select-String -Path (Join-Path $Dossier "2-embarque.log") -Pattern "^ABSENT ").Count
Note-Etape "fichiers embarqués" $(if ($absents) { "copiés, $absents sons ou effets pas importés (2-embarque.log)" } else { "copiés, tous les assets attendus sont là" })

# --- 3. Compilation, cuisson, empaquetage -----------------------------------------------------------------------------
$Sortie = Join-Path $Dossier "jeu"
$UatArgs = @("BuildCookRun", "-project=$Project", "-noP4", "-utf8output", "-unattended", "-platform=Win64", "-clientconfig=$Configuration", "-cook", "-stage", "-pak", "-iostore", "-compressed", "-prereqs", "-package", "-archive", "-archivedirectory=$Sortie")
if ($SansCompiler) { $UatArgs += "-skipbuild" } else { $UatArgs += "-build" }
if (Test-Path $EditorCmd) { $UatArgs += "-unrealexe=$EditorCmd" }
if ($Configuration -eq "Shipping") { $UatArgs += "-nodebuginfo" }
$code = Invoke-Outil "3-empaquetage.log" $Uat $UatArgs
Clear-Embarque
if ($code -ne 0) { Stop-Livraison "empaquetage" ("code $code. " + (Get-Erreurs "3-empaquetage.log")) }
$Jeu = Join-Path $Sortie "Windows"
$Exe = Join-Path $Jeu "BestSlayer.exe"
if (-not (Test-Path $Exe)) { Stop-Livraison "empaquetage" "BestSlayer.exe absent de $Jeu" }
Note-Etape "empaquetage" "fait"

# --- 4. Contenu relu --------------------------------------------------------------------------------------------------
$code = Invoke-Outil "4-contenu.log" $Python @("-B", $Outil, "--verifier", $Jeu)
if ($code -ne 0) { Stop-Livraison "contenu" (Get-Erreurs "4-contenu.log") }
Note-Etape "contenu" "conforme au manifeste"

# --- 5. Licences, crédits, mode d'emploi ------------------------------------------------------------------------------
Get-ChildItem $Jeu -Recurse -Include "*.pdb", "Manifest_*.txt" -File | Remove-Item -Force
$code = Invoke-Outil "5-annexes.log" $Python @("-B", $Outil, "--annexes", $Jeu)
if ($code -ne 0) { Stop-Livraison "licences" "voir 5-annexes.log" }
Note-Etape "licences" "jointes, avec les crédits et le mode d'emploi"

# Lance la copie du jeu et l'attend. Rend « fini » et le code de sortie
function Invoke-Jeu([string]$Copie, [string]$Ligne, [int]$Secondes) {
    $p = Start-Process -FilePath (Join-Path $Copie "BestSlayer.exe") -ArgumentList $Ligne -WorkingDirectory $Copie -PassThru
    $null = $p.Handle # garde ExitCode lisible après la fin
    $fini = $p.WaitForExit($Secondes * 1000)
    if (-not $fini) {
        # L'exécutable du dossier n'est qu'un lanceur : le vrai jeu est son enfant. Seuls les programmes de cette copie sont arrêtés
        Get-Process -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path.StartsWith($Copie) } | Stop-Process -Force
    }
    return @{ fini = $fini; code = $p.ExitCode }
}

function Clear-Releves([string[]]$Saves) { foreach ($s in $Saves) { foreach ($d in "PlayReport", "Livraison") { Remove-Item -Recurse -Force (Join-Path $s $d) -ErrorAction SilentlyContinue } } }

function Copy-Releves([string[]]$Saves, [string]$To) {
    New-Item -ItemType Directory -Force -Path $To | Out-Null
    foreach ($s in $Saves) { foreach ($d in "PlayReport", "Livraison") { if (Test-Path (Join-Path $s $d)) { Copy-Item -Recurse -Force (Join-Path $s "$d/*") $To } } }
}

function Get-Plantages([string[]]$Saves, $Depuis) {
    return @($Saves | ForEach-Object { Get-ChildItem (Join-Path $_ "Crashes") -Directory -ErrorAction SilentlyContinue } | Where-Object { $_.LastWriteTime -gt $Depuis })
}

# Fenêtre et qualité de celui qui livre, mises de côté pendant l'essai d'ouverture. Une copie vide : il n'y avait pas de fichier
function Save-Fenetre([string[]]$Fichiers) {
    foreach ($f in $Fichiers) {
        if (Test-Path "$f.avant-essai") { continue } # celle d'un essai coupé est la bonne : jamais écrasée
        if (Test-Path $f) { Move-Item -Force $f "$f.avant-essai" }
        else { New-Item -ItemType File -Force -Path "$f.avant-essai" | Out-Null }
    }
}

function Restore-Fenetre([string[]]$Fichiers) {
    foreach ($f in $Fichiers) {
        if (-not (Test-Path "$f.avant-essai")) { continue }
        if ((Get-Item "$f.avant-essai").Length -gt 0) { Move-Item -Force "$f.avant-essai" $f }
        else { Remove-Item -Force $f, "$f.avant-essai" -ErrorAction SilentlyContinue }
    }
}

# --- 6. Parties d'essai -----------------------------------------------------------------------------------------------
# Le jeu est copié hors du dépôt : rien de ce que le testeur n'aura pas ne peut l'aider. Il joue seul (-BSAutoPlay).
$rouges = 0
if ($SansJouer) {
    Note-Etape "parties d'essai" "NON FAITES (-SansJouer)"
} else {
    $Ailleurs = Join-Path ([System.IO.Path]::GetTempPath()) "bs-essai-$Commit"
    if (Test-Path $Ailleurs) { Remove-Item -Recurse -Force $Ailleurs }
    Copy-Item -Recurse $Jeu $Ailleurs
    # Shipping écrit dans le dossier de l'utilisateur, Development à côté du jeu
    $Saves = @((Join-Path $Ailleurs "BestSlayer/Saved"))
    if ($env:LOCALAPPDATA) { $Saves += (Join-Path $env:LOCALAPPDATA "BestSlayer/Saved") }
    # Un essai précédent coupé en route : ses réglages sont rendus avant tout nouveau lancement
    $Ini = @($Saves | ForEach-Object { Join-Path $_ "Config/Windows/GameUserSettings.ini" })
    Restore-Fenetre $Ini
    $Parties = @()
    foreach ($m in @(@("fantassin", "contremaitre", "fonderie"), @("severe", "grand_recycleur", "radome"), @("breche", "crapaud", "cour"))) {
        $nom = "$($m[0])-$($m[1])-$($m[2])"
        Clear-Releves $Saves
        $depuis = Get-Date
        # Pas d'adresse de carte : Shipping l'ignore, et DefaultEngine.ini ouvre déjà la partie complète
        $ligne = "-unattended -nosplash -windowed -ResX=1280 -ResY=720 -BSHero=$($m[0]) -BSBoss=$($m[1]) -BSMap=$($m[2]) -BSMode=tranche -BSSeed=12 -BSAutoPlay -BSAutoPlayKeepAlive -BSAutoPlayTimeout=$EssaiSecondes"
        $lance = Invoke-Jeu $Ailleurs $ligne ($EssaiSecondes + 180)
        $releve = [ordered]@{ nom = $nom; verdict = "rouge"; detail = "" }
        $to = Join-Path $Dossier "essai-$nom"
        Copy-Releves $Saves $to
        $crash = Get-Plantages $Saves $depuis
        $embarque = Join-Path $to "embarque.json"
        $jouee = Join-Path $to "play_report.json"
        if ($crash.Count) { $releve.detail = "plantage : $($crash[0].FullName)" }
        elseif (-not (Test-Path $embarque)) { $releve.detail = "le jeu ne s'est pas ouvert jusqu'au contrôle de ses fichiers" }
        else {
            $b = Get-Content $embarque -Raw -Encoding UTF8 | ConvertFrom-Json
            $releve.fichiers = $b.verdict
            if ($b.verdict -eq "casse") { $releve.detail = "fichiers vitaux manquants : " + (@($b.manquants) | Select-Object -First 5 | Out-String).Trim() }
            elseif (-not $lance.fini) { $releve.detail = "le jeu ne s'est pas refermé à temps" }
            elseif (-not (Test-Path $jouee)) { $releve.detail = "pas de rapport de partie, code $($lance.code)" }
            else {
                $j = Get-Content $jouee -Raw -Encoding UTF8 | ConvertFrom-Json
                $releve.issue = $j.issue
                $releve.vague = $j.vague
                $releve.ips = $j.ips_moyennes
                $releve.ms_99 = $j.ms_99e_centile
                $releve.chargements_en_jeu = $j.chargements_en_jeu
                if ("$($j.issue)" -match "non lanc|pas de directeur") { $releve.detail = $j.issue }
                elseif ([int]$j.vague -lt 1) { $releve.detail = "aucune vague jouée" }
                else {
                    $releve.verdict = if ([int]$j.chargements_en_jeu -gt 0 -or $b.verdict -ne "entier") { "à regarder" } else { "verte" }
                    $releve.detail = "issue « $($j.issue) », vague $($j.vague), {0:n0} images/s, 99e centile {1:n1} ms, {2} chargements en pleine vague, fichiers : {3}" -f $j.ips_moyennes, $j.ms_99e_centile, [int]$j.chargements_en_jeu, $b.verdict
                }
            }
        }
        if ($releve.verdict -eq "rouge") { $rouges++ }
        $Parties += $releve
        $Rapport["parties"] = $Parties
        Note-Etape "parties d'essai" "$($Parties.Count) jouées, $rouges rouges"
    }

    # Les parties ci-dessus sautent l'accueil et gardent la fenêtre de la ligne de commande : ni banc d'essai, ni profil d'image,
    # ni voile, ni gardien de cadence. Ce dernier essai ouvre le jeu comme un joueur, sauvegarde vierge et sans pilote.
    # Ne pas toucher au PC pendant ce temps : une fenêtre sans la main met la partie en pause
    foreach ($s in $Saves) { Remove-Item -Recurse -Force (Join-Path $s "Profil-EssaiLivraison") -ErrorAction SilentlyContinue }
    Clear-Releves $Saves
    $depuis = Get-Date
    try {
        Save-Fenetre $Ini
        $lance = Invoke-Jeu $Ailleurs "-unattended -nosplash -BSOuverture -BSProfil=EssaiLivraison" 420
    } finally {
        Restore-Fenetre $Ini
    }
    $to = Join-Path $Dossier "essai-ouverture"
    Copy-Releves $Saves $to
    $releve = [ordered]@{ nom = "ouverture comme chez un joueur"; verdict = "rouge"; detail = "" }
    $crash = Get-Plantages $Saves $depuis
    $ouverture = Join-Path $to "ouverture.json"
    if ($crash.Count) { $releve.detail = "plantage : $($crash[0].FullName)" }
    elseif (-not $lance.fini) { $releve.detail = "le jeu ne s'est pas refermé à temps" }
    elseif (-not (Test-Path $ouverture)) { $releve.detail = "pas de relevé d'ouverture, code $($lance.code)" }
    else {
        $o = Get-Content $ouverture -Raw -Encoding UTF8 | ConvertFrom-Json
        $releve.verdict = $o.verdict
        $releve.releve = $o
        $releve.detail = "{0} ; carte {1:n0}, processeur {2:n0}, palier « {3} », rayons {4}, 3D en {5} lignes, écran {6} Hz ; accueil à {7:n0} s, partie {8:n0} s après « Lancer » ; gardien {9:n0} s jugées, finesse au plus bas {10:p0}" -f `
            $o.raison, $o.banc_carte, $o.banc_processeur, $o.palier, $(if ($o.rayons) { "oui" } else { "non" }), $o.lignes, $o.ecran_hz, $o.accueil_s, ($o.partie_s - $o.voile_s), $o.secondes_jugees, $o.finesse_la_plus_basse
    }
    if ($releve.verdict -eq "rouge") { $rouges++ }
    $Parties += $releve
    $Rapport["parties"] = $Parties
    Note-Etape "ouverture" "$($releve.verdict), $($releve.detail)"
    Remove-Item -Recurse -Force $Ailleurs -ErrorAction SilentlyContinue
}

# --- 7. Archive -------------------------------------------------------------------------------------------------------
# tar est dans Windows 10 et 11 ; Compress-Archive refuse les fichiers de plus de 2 Go
if ($rouges) { Stop-Livraison "parties d'essai" "$rouges rouges : pas d'archive. Le jeu empaqueté reste dans $Jeu" }
$Nom = "BestSlayer-$Commit" + $(if ($SansJouer) { "-non-essaye" } else { "" })
Rename-Item $Jeu $Nom
$Zip = Join-Path $Dossier "$Nom.zip"
$code = Invoke-Outil "7-archive.log" "tar" @("-a", "-c", "-f", $Zip, "-C", $Sortie, $Nom)
if ($code -ne 0 -or -not (Test-Path $Zip)) { Stop-Livraison "archive" "tar a rendu $code" }
$Rapport["archive"] = $Zip
$Rapport["archive_mo"] = [math]::Round((Get-Item $Zip).Length / 1MB, 1)
$Rapport["sha256"] = (Get-FileHash $Zip -Algorithm SHA256).Hash
$aVoir = @($Rapport["parties"] | Where-Object { $_ -and $_.verdict -ne "verte" }).Count
$Rapport["resultat"] = if ($SansJouer) { "archive faite, jeu jamais lancé" } elseif ($aVoir) { "livrable, $aVoir partie(s) à regarder" } else { "livrable" }
Note-Etape "archive" "faite"
Write-Host "Prêt : $Zip"
Write-Host "Rapport : $(Join-Path $Dossier 'rapport.txt')"
exit 0
