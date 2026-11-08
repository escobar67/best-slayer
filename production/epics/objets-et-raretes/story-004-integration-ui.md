# Story 004: Brancher les offres dans l'écran de montée de niveau

> **Epic**: Objets & raretés
> **Status**: Ready
> **Layer**: Core
> **Type**: Integration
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

- [ ] levelup_ui.gd affiche l'offre générée par LootOffer
- [ ] Gameplay testé en jeu

---

## Implementation Notes

Modifie le gameplay : après décision du joueur.

---

## Files

- src/ui/levelup_ui.gd

---

## Test Evidence

**Story Type**: Integration
**Status**: [ ] Not yet created

---

## Dependencies

- Depends on: Story 001, XP 002
- Unlocks: —
