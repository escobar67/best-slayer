# Story 002: Formules d'armure, de critique et de PV max

> **Epic**: Stats & modificateurs
> **Status**: Complete
> **Layer**: Core
> **Type**: Logic
> **Estimate**: S
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-08

## Context

**GDD**: `design/gdd/stats-et-modificateurs.md`
**Requirement**: `TR-stats-002`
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

- [x] CA-07 : recharge bornée à 30 % de la base (cas du GDD à revoir, voir note)
- [x] CA-08 : courbe d'armure 0 / 10 / 50 / 100 / 150
- [x] CA-10 : un changement de PV max ne tue jamais

---

## Implementation Notes

`src/gameplay/stats/stat_formulas.gd`. **Note** : le GDD CA-07 annonce 0,21 s avec 2 × −20 % et ×0,7, mais F2 donne 0,294 s (0,7 × 0,6 × 0,7) ; le plancher 0,21 s est atteint avec des réductions plus fortes. Le test vérifie la formule F2 et le plancher ; le GDD est à corriger.

---

## Files

- `src/gameplay/stats/stat_formulas.gd`
- `tests/unit/stats/stat_block_test.gd`

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2, 2026-11-08)

---

## Dependencies

- Depends on: story-001-stat-block.md
- Unlocks: story-004
