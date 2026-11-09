# Story 002: Relances de l'offre (3 par partie)

> **Epic**: Objets & raretés
> **Status**: Complete
> **Layer**: Core
> **Type**: Logic
> **Estimate**: 3h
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

- [x] Relance tirée dans le flux loot_reroll:<slot>, offres passées inchangées
- [x] Relance refusée à 0 restante

---

## Implementation Notes

Compteur de relances côté serveur (ADR-0006).

---

## Files

- src/gameplay/items/reroll_state.gd

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2, 2026-11-09) — tests/integration/match_server_test.gd

---

## Dependencies

- Depends on: Story 001
- Unlocks: —

---

## Completion Notes

**Réalisé :**
- Compteur de relances dans `MatchServer` (`try_reroll`, `rerolls_left`, sauvegardé dans `snapshot`), refusé hors serveur et à 0.
- Relance tirée dans `loot_reroll:1` : les offres suivantes du flux `loot:1` sont inchangées (test).

**Écarts / points à suivre :**
- Emplacement fixe `1` (solo) ; l'emplacement par joueur viendra avec le réseau.
