# Story 003: Budget de puissance et générateur d'Uniques

> **Epic**: Objets & raretés
> **Status**: Complete
> **Layer**: Core
> **Type**: Logic
> **Estimate**: 5h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-10

## Context

**GDD**: `design/gdd/objets-et-raretes.md`
**Requirement**: `TR-objets-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0007 / ADR-0001
**ADR Decision Summary**: tirages via flux seedés SHA-256 ; données dans JSON
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: MEDIUM

---

## Acceptance Criteria

- [x] Budget F3 : 1/2/3/5/8 (±25 %) par rareté
- [x] Un Unique ne dépasse jamais un légendaire

---

## Implementation Notes

Ajoute fallback_item et le validateur de budget aux données.

---

## Files

- src/gameplay/items/power_budget.gd

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-10) — tests/unit/items/power_budget_test.gd, tests/unit/items/unique_generator_test.gd

---

## Dependencies

- Depends on: Story 001
- Unlocks: —

---

## Completion Notes (2026-11-10, session autonome de Claude)

- `src/gameplay/items/power_budget.gd` (F3) : points par objet (unités, couche mult, malus à 50 % soustraits, effets), `within_budget` (±25 % ; Unique ≤ 8 sans tolérance au-dessus), `out_of_budget` (observation sur le catalogue).
- `src/gameplay/items/unique_generator.gd` (F4) : budget 6–8, effet ≤ 3 points (hors effets bloqués par `max_stacks`), stat principale en couche mult, reste en add/flat, nom sans remise puis « II », id `unique:<slot>:<n>`. Branché dans `ItemDB.generate_unique` (remplace l'ancien générateur, comme prévu par le GDD Approved).
- Données : `loot_items.json` → `power_budget`, `fallback_item` (= `coeur_robuste`, provisoire), réglages F4 dans `unique_generator` ; `stats.json` → clés `*_factor` (couche mult) dans `item_stat_map`.
- **Interprétation** : pour une stat dont la base n'est pas 1 (PV max, base 100), l'unité de la couche mult est relative (20 PV / 100 = 0,2).
- **Observation (non corrigée)** : 4 objets du catalogue actuel sont hors budget F3 — `frenesie` (1 pt pour un rare), `plaques_blindage` (0,5), `oeil_chasseur` (0,67 pour un super rare), `coeur_reacteur_maudit` (2,58 pour un épique). La migration F5 du GDD les corrigerait ; non appliquée car elle change l'équilibrage → question à Juan David.
- Limites : noms déjà tirés oubliés après la reprise d'une partie suspendue (doublon de nom possible, sans effet de jeu).
