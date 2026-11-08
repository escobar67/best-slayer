# Story 003: Catalogue de stats dans les données

> **Epic**: Stats & modificateurs
> **Status**: Complete
> **Layer**: Core
> **Type**: Config/Data
> **Estimate**: S
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-08

## Context

**GDD**: `design/gdd/stats-et-modificateurs.md`
**Requirement**: `TR-stats-001`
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

- [x] CA-01 (partie catalogue) : `assets/data/stats.json` chargé par GameData, un bloc créé aux valeurs de base

---

## Implementation Notes

`assets/data/stats.json` ajouté au manifeste. Reste à valider qu'un objet n'utilise ni stat inconnue ni couche `mult` interdite par rareté (se fera avec la story d'intégration).

---

## Files

- `assets/data/stats.json`
- `assets/data/data_manifest.json`

---

## Test Evidence

**Story Type**: Config/Data
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2, 2026-11-08)

---

## Dependencies

- Depends on: story-001-stat-block.md
- Unlocks: story-004
