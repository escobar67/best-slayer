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
- **Migration F5 appliquée le 2026-11-10 (décision de Juan David)** : Frénésie +25 % vitesse d'attaque, Œil +20 % crit et +50 % dégâts critiques, Cœur Maudit ×1,5 dégâts (couche mult) et −30 PV, Plaques max 15, Sablier max 1. Seules les Plaques restent hors budget (Open Question 1 du GDD). Rééquilibrage induit : PV du boss de 20:00 9 500 → 14 000, boss final 24 000 → 40 000, croissance des PV ennemis 0,28 → 0,45 par vague (tests d'équilibrage, qui ignoraient aussi `max_stacks` : corrigé).
- Limites : noms déjà tirés oubliés après la reprise d'une partie suspendue (doublon de nom possible, sans effet de jeu).
