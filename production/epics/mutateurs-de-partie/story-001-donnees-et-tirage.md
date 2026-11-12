# Story 001: Catalogue des mutateurs et tirage à graine

> **Epic**: Mutateurs de partie
> **Status**: Complete
> **Layer**: Feature
> **Type**: Logic
> **Estimate**: 2h
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/mutateurs-de-partie.md` — R1, R2, R3, R6 ; F1, F2 ; CA-01, CA-02, CA-05 ; Edge Case « aucun mutateur compatible »
**ADR Governing Implementation**: ADR-0001, ADR-0007
**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] `assets/data/mutators.json` décrit les 5 mutateurs du GDD (poids, menace −2..+2, incompatibilités, portée, modificateurs, crochets) et le nombre de mutateurs par mode ; il est déclaré au manifeste et validé au chargement
- [x] Même graine ⇒ mêmes mutateurs, dans le même ordre (CA-01)
- [x] Deux mutateurs incompatibles ne sont jamais tirés ensemble (CA-02)
- [x] La somme des menaces reste dans [−2, +2] (CA-05)
- [x] Tirage pondéré sans remise, 8 essais au plus par emplacement, sinon moins de mutateurs ; aucun candidat ⇒ partie sans mutateur
- [x] Le flux `mutators` est inscrit au registre des flux (`Rng.FIXED_STREAMS`)

---

## Implementation Notes

`MutatorDraw` est un modèle pur (`RefCounted`, méthodes statiques) : le flux de hasard est injecté. Les stats nouvelles utilisées par les mutateurs (`damage_taken_mult`, `gravity_mult`, `jump_velocity_mult`, `dash_speed_mult`, `attack_cooldown_mult`) sont ajoutées au catalogue `stats.json` ici, leur lecture par le héros et les ennemis vient dans les stories 002 et 003.

---

## Files

- assets/data/mutators.json
- assets/data/data_manifest.json
- assets/data/stats.json
- src/gameplay/mutators/mutator_draw.gd
- tests/unit/mutators/mutator_draw_test.gd
- tests/unit/data/mutators_data_test.gd

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — mutator_draw_test.gd (12), mutators_data_test.gd (5) ; dossiers mutators + data + stats : 57 cas verts

---

## Dependencies

- Depends on: —
- Unlocks: 002, 003, 004, 005

---

## Completion Notes (2026-11-12, session autonome)

- Le flux `mutators` existait déjà dans `Rng.FIXED_STREAMS` : rien à ajouter au registre, un test le verrouille.
- Décision : mutateurs actifs dans les deux modes (`complete` 1 à 2, `tranche` 1) pour qu'on en voie dès la première partie. Réglable par `count_by_mode`.
- Décision : seule incompatibilité réelle du catalogue, Sang Chaud ↔ Double Boss ; Double Boss (+2) ne peut de toute façon s'accompagner que d'un mutateur de menace ≤ 0.
- `data_version` du manifeste non modifié (d'autres agents ajoutent des données cette nuit) ; le `content_hash` change, donc une partie suspendue avant cette version sera refusée à la reprise, comme pour tout changement de données.
