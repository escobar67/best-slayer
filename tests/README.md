# Tests — Best Slayer

**Engine**: Godot 4.7.2
**Test Framework**: GdUnit4 6.2.2 (`addons/gdUnit4/`, avec un **U** majuscule)
**CI**: `.github/workflows/tests.yml`
**Setup date**: 2026-11-08

## Directory Layout

```
tests/
  unit/           # Tests isolés (formules, machines à états, logique)
  integration/    # Tests entre systèmes, sauvegarde/chargement
  smoke/          # Liste des chemins critiques pour /smoke-check
```

```
production/qa/
  evidence/       # Captures d'écran et validations manuelles
```

## Running Tests

**Un seul script, partout** (PC, sessions cloud, CI GitHub) — la suite tourne sans écran :

- Windows : double-clic sur `tools\run_tests.bat` (ou `tools\run_tests.bat res://tests/unit/perf` pour un dossier).
- Linux, cloud, CI : `tools/run_tests.sh [chemins…]` (télécharge Godot 4.7.2 s'il manque ; `GODOT=<binaire>` pour en choisir un).
- Pour itérer : `tools/run_tests.sh --rapide` (ou `tools\run_tests.bat --rapide`) = `res://tests/unit` seul, environ 2 min
  pour ~2 000 cas (mesuré le 2026-12-09 en cloud), contre ~20 min pour la suite complète de la CI (intégration, scènes).
- Journal : `reports/test-log.txt` ; code de sortie 0 = vert.

Ou dans l'éditeur : onglet **GdUnit** (en bas) → clic droit sur `tests/` → *Run Tests*.
Activer le plugin une fois : Projet → Paramètres du projet → Plugins → GdUnit4 ✓.

## Test d'or du solo (E00)

`tests/integration/match/solo_golden_test.gd` joue 60 s simulées (3 600 ticks, ≈ 1 min réelle) d'une partie solo à
graine fixe, Fantassin piloté par `src/gameplay/player/scripted_input.gd`, et compare le déroulé (snapshot du
MatchServer, éliminations, offres, niveau, XP, PV, position…) à `tests/integration/match/fixtures/solo_golden_fantassin.<os>.json`.
Une référence par système (`linux`, `windows`…) : Jolt et les flottants peuvent différer d'un système à l'autre. Sans
référence pour le système courant, le test avertit et passe sans comparer.

Réécrire la référence (écart **voulu** seulement, commit séparé qui dit pourquoi) :

```
BS_UPDATE_GOLDEN=1 godot --headless -s -d --remote-debug tcp://127.0.0.1:0 res://addons/gdUnit4/bin/GdUnitCmdTool.gd -a res://tests/integration/match --ignoreHeadlessMode
```

PowerShell : `$env:BS_UPDATE_GOLDEN = "1"`, la commande ci-dessus avec l'exécutable `_console.exe`, puis
`Remove-Item Env:BS_UPDATE_GOLDEN`.

## Réseau (plan multijoueur E10-E17)

Tests sans réseau et « deux machines dans un seul processus » (une branche de scène et un SceneMultiplayer chacune,
transport en mémoire `src/net/fake_transport.gd` ou ENet sur 127.0.0.1) :

```
godot --headless -s -d --remote-debug tcp://127.0.0.1:0 res://addons/gdUnit4/bin/GdUnitCmdTool.gd -a res://tests/unit/net -a res://tests/integration/net --ignoreHeadlessMode
```

Harnais à plusieurs processus (vrai jeu sans écran, ENet, profils séparés par `HOME` / XDG, bots scriptés ; bash +
python3, Git Bash sous Windows avec `GODOT` = chemin de l'exécutable `_console.exe`) :

```
tools/net/run_two.sh connect 10                          # « OK » : invité accepté, mêmes héros, mêmes positions
tools/net/run_two.sh connect 10 --guest-data-version=27  # doit afficher « ÉCHEC : invité 1 refusé … data_version »
tools/net/run_two.sh match 60                            # 60 ennemis de charge : empreintes toutes identiques,
                                                         # ennemis vus chez l'invité, descendant moyen ≤ 40 ko/s,
                                                         # mêmes éliminations des deux côtés
tools/net/run_bots.sh 15                                 # 1 hôte + 3 invités bots
```

À la main, deux fenêtres : `godot --path . -- --net=host` puis `godot --path . -- --net=join:127.0.0.1` (ou les boutons
« Héberger une coop (en ligne) » / « Rejoindre une coop… » de l'accueil). Ajouter `--bot` pour un poste joué par le bot.
En partie, F3 affiche l'écran réseau (rôle, ping, perte, débits, instantanés, empreintes) ; journal par seconde dans
`user://logs/net_<rôle>_<date>.log`. Boss chez l'invité : hôte lancé avec `--net-boss=contremaitre` (le boss vient 3 s
après le départ, sans dégâts), capture du télégraphe vu par l'invité avec `tools/qa/capture_net_guest.gd` (option
`decor`, mode d'emploi en tête du fichier). `tests/integration/net/net_guest_replicas_test.gd` rejoue 60 s de partie dans la
vraie arène d'un invité (≈ 75 s).

## Mesure de performance réelle (feuille de route M0)

`tests/perf/arena_60_enemies.tscn` mesure le **vrai rendu** sur la machine (V-Sync coupée) : Cour des Astres puis
Radôme 12, arène vide, 30 puis 60 ennemis, combo, compétence. Images/s, 1 % bas, 95e centile, temps GPU, appels de
dessin, verdict par rapport au budget ADR-0012 (16,6 ms, 2 000 appels).

- Windows : double-clic sur `tools/perf/mesure_perf.bat` (≈ 2 min, ne pas toucher au clavier).
- Éditeur : ouvrir la scène, F6 (héros, nombre d'ennemis, cartes et durée réglables dans l'inspecteur).
- Ligne de commande : `<godot> --path . res://tests/perf/arena_60_enemies.tscn -- <héros> <ennemis> <secondes> --quit`.
- Rapport : `production/qa/perf/arena_60_ennemis_<date>.md` (dossier utilisateur du jeu hors éditeur).
- Dans le cloud (rendu logiciel), les chiffres ne veulent rien dire : seule la mesure sur le PC compte.
  `tools/qa/bench_arena.gd` reste le banc de simulation sans rendu.

### Partie chargée (vraie fin de partie)

`tests/perf/partie_chargee.gd` mesure une **vraie partie** à partir de la vague 14, jusqu'à la victoire ou au plafond de
15 min réelles (boss final compris) (vraies vagues, élites, portes,
objets et niveaux cumulés, butin, deux boss, HUD complet), jouée par le bot de `tools/balance/partie_mesuree.gd`.
Rapport vague par vague et boss par boss : images/s, 1 % bas, 95e centile, saccades (> 33 ms), temps GPU, traitement
et simulation, appels de dessin, ennemis en vie, et les 10 images les plus longues avec leur moment.

- Windows : double-clic sur `tools/perf/mesure_partie_chargee.bat` (≈ 3 min de préparation sans fenêtre, puis
  15 min de mesure avec la fenêtre du jeu ; ne pas toucher au clavier). Autre héros : `mesure_partie_chargee.bat severe`.
- Deux passes : `-- preparer [heros=…] [graine=1] [depuis=14] [carte=cour|radome]` (sans écran, `--fixed-fps 60`,
  suspend la partie avant la vague `depuis`) puis `-- mesurer [minutes=15]` (avec rendu, V-Sync coupée).
- Profil à part (`user://mesure_partie_chargee/`) : la progression et la partie suspendue du joueur ne sont pas touchées.
  Héros soigné sous 90 % des PV (aucune mort ne coupe la mesure). Plafond solo : 30 ennemis en vie.
- Rapport : `production/qa/perf/partie_chargee_<héros>_<date>.md` depuis l'éditeur, sinon `user://perf/`.
- Sans écran (`--headless`), seules les colonnes « Traitement » et « Simulation » ont un sens (temps CPU).

## Test Naming

- Fichier `[système]_[fonctionnalité]_test.gd`, fonction `test_[scénario]_[attendu]`.

## Story Type → Test Evidence

| Story Type | Required Evidence | Location |
|---|---|---|
| Logic | Automated unit test — must pass | `tests/unit/[system]/` |
| Integration | Integration test OR playtest doc | `tests/integration/[system]/` |
| Visual/Feel | Screenshot + lead sign-off | `production/qa/evidence/` |
| UI | Retained screenshot of each screen touched | `production/qa/evidence/` |
| Config/Data | Smoke check pass | `production/qa/smoke-*.md` |

## CI

Les tests tournent à chaque push sur `main` et à chaque pull request (`.github/workflows/tests.yml`), avec
`tools/run_tests.sh` : exactement la même suite que sur le PC. Ne pas revenir à un lancement sous faux écran (xvfb) :
le rendu logiciel rend les tests qui affichent des images des centaines de fois plus lents (job tué à 50 min le 2026-12-02).
