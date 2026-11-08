# Story 001: StatBlock : couches, ordre, retrait et expiration

> **Epic**: Stats & modificateurs
> **Status**: Complete
> **Layer**: Core
> **Type**: Logic
> **Estimate**: M
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-08

## Context

**GDD**: `design/gdd/stats-et-modificateurs.md`
**Requirement**: `TR-stats-001`, `TR-stats-002`, `TR-stats-003`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0008: Stats et modificateurs : bloc de stats unique par combattant
**ADR Decision Summary**: Un `StatBlock` par combattant, propriétaire unique des stats : catalogue fermé, trois couches (plat, additif, multiplicatif) étiquetées par source, cache recalculé à la modification, signal `stat_changed`.
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW
**Engine Notes**: `RefCounted` et signaux stables ; `get` masque `Object.get()` : l'accesseur s'appelle `get_stat`.

**Control Manifest Rules (this layer)**:
- Required: toute modification passe par `add_modifier` ; catalogue fermé dans `assets/data/stats.json`
- Forbidden: écrire une stat directement dans un héros ou un ennemi ; modificateur `meta:*`
- Guardrail: recalcul seulement à la modification

---

## Acceptance Criteria

- [x] CA-02 : base 10, 2 × add +0,15, 1 × mult ×1,5 → 19,5 ; dégât attendu 21,45
- [x] CA-03 : résultat identique pour les 120 permutations d'ajout
- [x] CA-04 : `remove_source` et expiration en ticks
- [x] CA-05 : aucune dérive après 10 000 cycles ajout/retrait
- [x] CA-06 : plancher et plafond, `at_cap` / `at_floor` dans `get_breakdown`

---

## Implementation Notes

`src/gameplay/stats/stat_block.gd`. Sommes triées avant calcul pour que l'ordre d'ajout n'ait aucun effet. Refuse stat inconnue, couche inconnue et source `meta:*`.

---

## Files

- `src/gameplay/stats/stat_block.gd`
- `tests/unit/stats/stat_block_test.gd`

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2, 2026-11-08)

---

## Dependencies

- Depends on: None
- Unlocks: stories 002, 003, 004
