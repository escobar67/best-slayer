# Story 003: Brancher vies, réapparition et chrono dans le jeu

> **Epic**: Gestion de partie
> **Status**: Ready
> **Layer**: Core
> **Type**: Integration
> **Estimate**: 8h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-08

## Context

**GDD**: `design/gdd/gestion-de-partie.md`
**Requirement**: `TR-gestion-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0011
**ADR Decision Summary**: cycle de vie de la partie piloté par le serveur
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: MEDIUM

---

## Acceptance Criteria

- [ ] La mort ne donne plus la défaite immédiate (2 réapparitions)
- [ ] Écran de fin avec résultat, durée, code de seed
- [ ] Gameplay testé en jeu

---

## Implementation Notes

Modifie le gameplay (vies, réapparition) : après décision du joueur.

---

## Files

- src/gameplay/waves/wave_manager.gd

---

## Test Evidence

**Story Type**: Integration
**Status**: [ ] Not yet created

---

## Dependencies

- Depends on: Story 002
- Unlocks: —
