# Story 004: Intégrer StatBlock dans le héros et les objets

> **Epic**: Stats & modificateurs
> **Status**: Complete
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

- [x] Le héros utilise un `StatBlock` à la place du dictionnaire `stats` de `player.gd`
- [x] Les objets appellent `add_modifier` avec leur source (`item:<id>`)
- [x] `crit_damage` remplace le ×2 écrit en dur (CA-09)
- [x] Les ennemis ont leur propre bloc ; le serveur seul modifie (CA-11, CA-13)
- [x] Fiche de stats (Tab) avec la décomposition par source (CA-14)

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
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2, 2026-11-08) — tests/integration/arena_combat_test.gd, tests/unit/stats/stat_catalog_test.gd, tests/unit/ui/hud_model_test.gd

---

## Dependencies

- Depends on: stories 001, 002, 003
- Unlocks: None

---

## Completion Notes

**Terminé le** 2026-11-08 (session de travail autonome, suite 219/219 verte).

**Réalisé :**
- Le héros et chaque ennemi possèdent un `StatBlock` ; le dictionnaire `stats` est supprimé ; les objets posent leurs modificateurs sous la source `item:<id>`.
- L'interface lit le détail par source (`get_breakdown`) : panneau Tab du HUD et aperçu avant→après de l'écran d'amélioration.

**Écarts / points à suivre :**
- Le bonus de niveau (+3 PV max, +1,5 % de dégâts) et l'armure de base du héros (10 points) s'appliquent désormais réellement.
