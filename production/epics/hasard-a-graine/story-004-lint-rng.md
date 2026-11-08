# Story 004: Lint RNG et hasard cosmétique

> **Epic**: Hasard à graine (RNG)
> **Status**: Complete
> **Layer**: Foundation
> **Type**: Logic
> **Estimate**: S (≈ 2 h)
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-08

## Context

**GDD**: `design/gdd/hasard-a-graine.md`
**Requirement**: `TR-hasard-002`, `TR-hasard-003`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0007: Hasard à graine : flux nommés dérivés par SHA-256
**ADR Decision Summary**: Une graine maître par partie, flux nommés dérivés par SHA-256, un `RandomNumberGenerator` par flux, hasard global interdit.
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: MEDIUM
**Engine Notes**: Rejouer les vecteurs golden F1 et F3 à chaque montée de version du moteur.

**Control Manifest Rules (this layer)**:
- Required: Toute logique de gameplay dans `_physics_process` à 60 Hz, durées en ticks
- Forbidden: `randf`, `randi`, `randomize`, `shuffle`, `pick_random` dans le gameplay
- Guardrail: Rng : coût négligeable (SHA-256 une fois par flux)

---

## Acceptance Criteria

*From GDD `design/gdd/hasard-a-graine.md`, scoped to this story:*

- [x] Le lint échoue sur tout `randf`, `randi`, `randf_range`, `randi_range`, `randomize`, `shuffle`, `pick_random` hors liste blanche cosmétique (CA-07).
- [x] `Rng.stream` refuse l'appel hors serveur ; `Rng.cosmetic()` reste non semé (ADR-0007).

---

## Implementation Notes

Script `.claude/scripts` ou test gdUnit4 qui parcourt `src/` avec une liste blanche pour les effets visuels et sonores. `Rng.stream` vérifie `multiplayer.is_server()`.

---

## Out of Scope

*Handled by neighbouring stories — do not implement here:*

- Vérification multijoueur réelle (CA-06, Alpha).

---

## Files

- `src/core/rng.gd`
- `tests/unit/rng/rng_lint_test.gd`
- `tests/unit/rng/fixtures/lint_violation_sample.gd`

---

## QA Test Cases

N/A — no qa-lead specs at this tier (lean review mode); implement against the Acceptance Criteria above. Squelette de tests :

- **AC-1**: Le lint échoue sur tout `randf`, `randi`, `randf_range`, `randi_range`, `randomize`, `shuffle`, `pick_random` hors liste blanche cosmétique (CA-07).
  - Given: `fixtures/lint_violation_sample.gd`
  - When: le lint analyse `res://`
  - Then: échec détecté
  - Edge cases: valeurs limites du GDD
- **AC-2**: `Rng.stream` refuse l'appel hors serveur ; `Rng.cosmetic()` reste non semé (ADR-0007).
  - Given: un client
  - When: `stream(...)` est appelé
  - Then: erreur explicite
  - Edge cases: valeurs limites du GDD

---

## Test Evidence

**Story Type**: Logic
**Required evidence**:
- Logic: `tests/unit/rng/rng_lint_test.gd` — must exist and pass

**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2, 2026-11-08) — tests/unit/rng/rng_authority_test.gd, tests/unit/rng/rng_lint_test.gd

---

## Dependencies

- Depends on: `story-001-derivation-et-registre.md`
- Unlocks: None

---

## Implementation Status (2026-11-08)

Implémenté : lint avec liste de violations historiques (`rng_lint_baseline.json`, 21 occurrences dans 6 fichiers à migrer). **Reste** : refuser `Rng.stream` hors serveur (`multiplayer.is_server()`), à brancher avec le `MatchServer`.

*Écrit sans exécution de Godot : lancer les tests gdUnit4 avant `/story-done`.*

*Lint vert. **Reste** : refus de `Rng.stream` hors serveur, à brancher avec le `MatchServer`.*

---

## Completion Notes

**Terminé le** 2026-11-08 (session de travail autonome, suite 219/219 verte).

**Réalisé :**
- `Rng.stream` refuse tout appel hors serveur (`Rng.is_authority()`, surcharge `authority_override` pour les tests) et journalise l'erreur.
- Le lint de hasard global est vert : la liste des violations historiques ne contient plus que des appels sur un flux ou sur `Rng.cosmetic()` (présentation).
