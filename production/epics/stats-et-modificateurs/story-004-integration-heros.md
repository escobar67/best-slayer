# Story 004: Intégrer StatBlock dans le héros et les objets

> **Epic**: Stats & modificateurs
> **Status**: Ready
> **Layer**: Core
> **Type**: Integration
> **Estimate**: L
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-08

## Context

**GDD**: `design/gdd/stats-et-modificateurs.md`
**Requirement**: `TR-stats-001`, `TR-stats-004`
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

- [ ] Le héros utilise un `StatBlock` à la place du dictionnaire `stats` de `player.gd`
- [ ] Les objets appellent `add_modifier` avec leur source (`item:<id>`)
- [ ] `crit_damage` remplace le ×2 écrit en dur (CA-09)
- [ ] Les ennemis ont leur propre bloc ; le serveur seul modifie (CA-11, CA-13)
- [ ] Fiche de stats (Tab) avec la décomposition par source (CA-14)

---

## Implementation Notes

**Modifie le gameplay du héros** : à faire par petites étapes avec test de jeu entre chacune. Migrer `stat(key)` pour lire `get_stat`, puis les objets, puis `crit_damage`.

---

## Files

- `src/gameplay/player/player.gd`
- `src/gameplay/progression/item_database.gd`
- `tests/integration/stats/`

---

## Test Evidence

**Story Type**: Integration
**Status**: [ ] Not yet created

---

## Dependencies

- Depends on: stories 001, 002, 003
- Unlocks: None
