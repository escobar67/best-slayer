# Story 003: Budget de puissance et générateur d'Uniques

> **Epic**: Objets & raretés
> **Status**: Ready
> **Layer**: Core
> **Type**: Logic
> **Estimate**: 5h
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

- [ ] Budget F3 : 1/2/3/5/8 (±25 %) par rareté
- [ ] Un Unique ne dépasse jamais un légendaire

---

## Implementation Notes

Ajoute fallback_item et le validateur de budget aux données.

---

## Files

- src/gameplay/items/power_budget.gd

---

## Test Evidence

**Story Type**: Logic
**Status**: [ ] Not yet created

---

## Dependencies

- Depends on: Story 001
- Unlocks: —
