# Story 001: Offres d'objets et Chance (calcul pur)

> **Epic**: Objets & raretés
> **Status**: Complete
> **Layer**: Core
> **Type**: Logic
> **Estimate**: 4h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-08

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

- [x] Poids de rareté F1 (550/280/100/50/20/15 à Chance 0, plafond Chance 1.0)
- [x] Offre de 3 objets distincts tirés dans un flux seedé, identique à graine égale
- [x] Objets à max_stacks atteint jamais proposés
- [x] Complément par fallback_item si le tirage échoue

---

## Implementation Notes

Module pur `loot_offer.gd` sur GameRng. Non branché sur levelup_ui.gd. Pas encore d'Unique ni de fallback_item dans loot_items.json.

---

## Files

- src/gameplay/items/loot_offer.gd
- tests/unit/items/loot_offer_test.gd

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2, 2026-11-08)

---

## Dependencies

- Depends on: Hasard à graine 002
- Unlocks: Story 002, 003
