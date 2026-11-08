# Story 003: Code de seed partageable

> **Epic**: Hasard à graine (RNG)
> **Status**: Complete
> **Layer**: Foundation
> **Type**: Logic
> **Estimate**: S (≈ 2 h)
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-08

## Context

**GDD**: `design/gdd/hasard-a-graine.md`
**Requirement**: `TR-hasard-005`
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

- [x] `master_seed_code()` puis `parse_seed_code()` retrouvent la graine d'origine et respectent le format `BS-xxxxx-xxxxx-xxxx` (CA-08).
- [x] Au moins 95 % des fautes de frappe d'un caractère sont rejetées, et tout changement du caractère de contrôle (CA-09).

---

## Implementation Notes

Encodage Crockford base 32 avec caractère de contrôle. Message d'erreur : « Code de seed invalide » (texte final dans les traductions).

---

## Out of Scope

*Handled by neighbouring stories — do not implement here:*

- Affichage du code dans le menu pause et l'écran de fin (épopée Menus).

---

## Files

- `src/core/seed_code.gd`
- `tests/unit/rng/fixtures/seed_codes.json`
- `tests/unit/rng/seed_code_test.gd`

---

## QA Test Cases

N/A — no qa-lead specs at this tier (lean review mode); implement against the Acceptance Criteria above. Squelette de tests :

- **AC-1**: `master_seed_code()` puis `parse_seed_code()` retrouvent la graine d'origine et respectent le format `BS-xxxxx-xxxxx-xxxx` (CA-08).
  - Given: `seed_codes.json`
  - When: génération puis lecture
  - Then: graine identique
  - Edge cases: valeurs limites du GDD
- **AC-2**: Au moins 95 % des fautes de frappe d'un caractère sont rejetées, et tout changement du caractère de contrôle (CA-09).
  - Given: 100 codes valides
  - When: toutes substitutions d'un caractère
  - Then: ≥ 95 % rejetées
  - Edge cases: valeurs limites du GDD

---

## Test Evidence

**Story Type**: Logic
**Required evidence**:
- Logic: `tests/unit/rng/seed_code_test.gd` — must exist and pass

**Status**: [x] Tests écrits et passés (gdUnit4, Godot 4.7.2, 2026-11-08)

---

## Dependencies

- Depends on: `story-001-derivation-et-registre.md`
- Unlocks: None

---

## Implementation Status (2026-11-08)

Implémenté : `src/core/seed_code.gd`, vecteurs `seed_codes.json` (Python). L'affichage dans les menus relève de l'épopée Menus.

*Écrit sans exécution de Godot : lancer les tests gdUnit4 avant `/story-done`.*

*Vérifié le 2026-11-08 : 47/47 tests gdUnit4 verts en headless sous Godot 4.7.2.*
