# Story 003: Budget de puissance et générateur d'Uniques

> **Epic**: Objets & raretés
> **Status**: Complete
> **Layer**: Core
> **Type**: Logic
> **Estimate**: 5h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-09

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
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2, 2026-11-09) — tests/unit/progression/item_budget_test.gd

---

## Dependencies

- Depends on: Story 001
- Unlocks: —

---

## Completion Notes

**Réalisé :**
- Budget F3 (`item_budget.gd`, table de points dans `loot_items.json` → `budget`) ; tout le catalogue respecte 1/2/3/5/8 ±25 % (test), `fallback_item` ajouté.
- Générateur d'Uniques F4 : budget 6–8, effet ≤ 3 points, stat principale en couche `mult`, arrondi vers le moins puissant ; jamais au-dessus d'un légendaire (300 tirages testés).
- Valeurs F5 appliquées (Frénésie +25 %, Œil du Chasseur +20 %/+0,5, Cœur de Réacteur ×1,5, Sablier 1 exemplaire).

**Écarts / points à suivre :**
- Plaques de Blindage exemptée (question ouverte du GDD).
- Les buffs F5 ont fait monter le DPS simulé : PV des boss recalés à 6 200 / 14 800 / 41 500 et croissance des ennemis à 0,42 par vague (tests d'équilibrage).
