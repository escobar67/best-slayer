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

Depuis le dossier du projet (PowerShell ou terminal) :

```
"C:/Program Files/Godot/Godot_v4.7.2-stable_win64_console.exe" --headless --path . --import
"C:/Program Files/Godot/Godot_v4.7.2-stable_win64_console.exe" --headless -s -d --remote-debug tcp://127.0.0.1:0 res://addons/gdUnit4/bin/GdUnitCmdTool.gd -a res://tests --ignoreHeadlessMode
```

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

Les tests tournent à chaque push sur `main` et à chaque pull request.
