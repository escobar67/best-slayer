# Story 001: Dérivation des flux (F1) et registre des noms

> **Epic**: Hasard à graine (RNG)
> **Status**: Complete
> **Layer**: Foundation
> **Type**: Logic
> **Estimate**: M (≈ 4 h)
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-08

## Context

**GDD**: `design/gdd/hasard-a-graine.md`
**Requirement**: `TR-hasard-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0007: Hasard à graine : flux nommés dérivés par SHA-256
**ADR Decision Summary**: Une graine maître par partie, flux nommés dérivés par SHA-256, un `RandomNumberGenerator` par flux, hasard global interdit.
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: MEDIUM
**Engine Notes**: Rejouer les vecteurs golden F1 et F3 à chaque montée de version du moteur.

**Control Manifest Rules (this layer)**:
- Required: Toute valeur d'équilibrage vit dans `assets/data/` ; lire par `GameData.get_domain(name)` (lecture seule)
- Forbidden: Modifier un dictionnaire renvoyé par `GameData`
- Guardrail: GameData : chargement < 50 ms et < 2 Mo

---

## Acceptance Criteria

*From GDD `design/gdd/hasard-a-graine.md`, scoped to this story:*

- [x] Les graines de flux calculées sous Godot égalent `golden_f1.json` (référence Python), pour les graines 0, 1, 2⁶³, 2⁶⁴−1 (CA-01).
- [x] Créer des flux dans un autre ordre ou après 50 tirages ailleurs ne change aucune séquence (CA-03).
- [x] `stream("wavs")` ou un flux hors partie lève une erreur explicite ; `begin_match(0)` passe à l'état Semé (CA-13).

---

## Implementation Notes

Dériver `stream_seed = SHA-256(master, name, slot)` (premiers 8 octets) avec `HashingContext`. Registre fermé de constantes de noms. États : Non semé → Semé → Terminé. Créer les vecteurs `tests/unit/rng/fixtures/golden_f1.json` avec Python `hashlib`.

---

## Out of Scope

*Handled by neighbouring stories — do not implement here:*

- Story 002 : tirages, pondération et état du flux.

---

## Files

- `src/core/rng.gd`
- `tests/unit/rng/fixtures/golden_f1.json`
- `tests/unit/rng/rng_derivation_test.gd`

---

## QA Test Cases

N/A — no qa-lead specs at this tier (lean review mode); implement against the Acceptance Criteria above. Squelette de tests :

- **AC-1**: Les graines de flux calculées sous Godot égalent `golden_f1.json` (référence Python), pour les graines 0, 1, 2⁶³, 2⁶⁴−1 (CA-01).
  - Given: `golden_f1.json`
  - When: on calcule F1
  - Then: égalité exacte
  - Edge cases: valeurs limites du GDD
- **AC-2**: Créer des flux dans un autre ordre ou après 50 tirages ailleurs ne change aucune séquence (CA-03).
  - Given: une graine fixe
  - When: `waves` tire 50 fois avant `arena`
  - Then: `arena` identique
  - Edge cases: valeurs limites du GDD
- **AC-3**: `stream("wavs")` ou un flux hors partie lève une erreur explicite ; `begin_match(0)` passe à l'état Semé (CA-13).
  - Given: un nom inconnu
  - When: on demande le flux
  - Then: erreur, aucun flux créé
  - Edge cases: valeurs limites du GDD

---

## Test Evidence

**Story Type**: Logic
**Required evidence**:
- Logic: `tests/unit/rng/rng_derivation_test.gd` — must exist and pass

**Status**: [x] Tests écrits et passés (gdUnit4, Godot 4.7.2, 2026-11-08)

---

## Dependencies

- Depends on: None
- Unlocks: `story-002-flux-et-tirages.md`, `story-003-code-de-seed.md`, `story-004-lint-rng.md`

---

## Implementation Status (2026-11-08)

Implémenté : `src/core/rng.gd` (F1, registre, états, snapshot), vecteurs `golden_f1.json` (Python).

*Écrit sans exécution de Godot : lancer les tests gdUnit4 avant `/story-done`.*

*Vérifié le 2026-11-08 : 47/47 tests gdUnit4 verts en headless sous Godot 4.7.2.*
