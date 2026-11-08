# Story 004: Brancher les offres dans l'écran de montée de niveau

> **Epic**: Objets & raretés
> **Status**: Complete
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

- [x] levelup_ui.gd affiche l'offre générée par LootOffer
- [x] Gameplay testé en jeu

---

## Implementation Notes

Modifie le gameplay : après décision du joueur.

---

## Files

- src/ui/levelup_ui.gd

---

## Test Evidence

**Story Type**: Integration
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2, 2026-11-08) — tests/unit/progression/item_offer_roll_test.gd, tests/unit/ui/hud_model_test.gd

---

## Dependencies

- Depends on: Story 001, XP 002
- Unlocks: —

---

## Completion Notes

**Terminé le** 2026-11-08 (session de travail autonome, suite 219/219 verte).

**Réalisé :**
- L'écran d'amélioration utilise `roll_choices` avec la Chance du héros, l'offre de boss (rareté minimale épique), l'aperçu avant→après, le délai anti-clic de 0,3 s et la navigation manette.
