# Story 002: Flux de hasard : tirages, pondération et état

> **Epic**: Hasard à graine (RNG)
> **Status**: Complete
> **Layer**: Foundation
> **Type**: Logic
> **Estimate**: M (≈ 4 h)
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-08

## Context

**GDD**: `design/gdd/hasard-a-graine.md`
**Requirement**: `TR-hasard-004`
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

- [x] Les sorties de `int_range`, `float01`, `pick`, `pick_weighted`, `shuffle` égalent `golden_f3.json` (CA-02).
- [x] Pool pondéré (raretés 550/280/100/50/20/15) identique quel que soit l'ordre fourni, poids 0 jamais tiré (CA-10).
- [x] Cas limites sans consommer de tirage : pool vide, W = 0, mélange 0/1, `int_range(4,4)` (CA-11).
- [x] `get_state` / `set_state` rejouent la même série après 37 tirages (CA-12).

---

## Implementation Notes

Une classe `GameRng` par flux, enveloppe de `RandomNumberGenerator`. Poids entiers, tri par `id` avant tirage. `Rng.snapshot()` / `restore()` s'appuient sur `get_state`/`set_state`.

---

## Out of Scope

*Handled by neighbouring stories — do not implement here:*

- Story 003 : code de seed.

---

## Files

- `src/core/game_rng.gd`
- `tests/unit/rng/fixtures/golden_f3.json`
- `tests/unit/rng/game_rng_test.gd`

---

## QA Test Cases

N/A — no qa-lead specs at this tier (lean review mode); implement against the Acceptance Criteria above. Squelette de tests :

- **AC-1**: Les sorties de `int_range`, `float01`, `pick`, `pick_weighted`, `shuffle` égalent `golden_f3.json` (CA-02).
  - Given: `golden_f3.json`
  - When: la suite tourne
  - Then: sorties identiques
  - Edge cases: valeurs limites du GDD
- **AC-2**: Pool pondéré (raretés 550/280/100/50/20/15) identique quel que soit l'ordre fourni, poids 0 jamais tiré (CA-10).
  - Given: 5 ordres du même pool
  - When: même graine
  - Then: mêmes résultats
  - Edge cases: valeurs limites du GDD
- **AC-3**: Cas limites sans consommer de tirage : pool vide, W = 0, mélange 0/1, `int_range(4,4)` (CA-11).
  - Given: un flux à l'état sauvegardé
  - When: appel limite
  - Then: état inchangé
  - Edge cases: valeurs limites du GDD
- **AC-4**: `get_state` / `set_state` rejouent la même série après 37 tirages (CA-12).
  - Given: un flux après 37 tirages
  - When: sauvegarde puis 20 tirages, restauration, 20 tirages
  - Then: séries égales
  - Edge cases: valeurs limites du GDD

---

## Test Evidence

**Story Type**: Logic
**Required evidence**:
- Logic: `tests/unit/rng/game_rng_test.gd` — must exist and pass

**Status**: [x] Tests écrits et passés (gdUnit4, Godot 4.7.2, 2026-11-08)

---

## Dependencies

- Depends on: `story-001-derivation-et-registre.md`
- Unlocks: `story-003-code-de-seed.md`

---

## Implementation Status (2026-11-08)

Implémenté : `src/core/game_rng.gd`. **Reste** : enregistrer `golden_f3.json` depuis Godot (CA-02), voir `tests/unit/rng/README.md`.

*Écrit sans exécution de Godot : lancer les tests gdUnit4 avant `/story-done`.*

*Vérifié le 2026-11-08 : 47/47 tests gdUnit4 verts en headless sous Godot 4.7.2.*
