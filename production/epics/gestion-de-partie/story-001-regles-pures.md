# Story 001: Règles de partie pures (chrono, vies, séries, défaite, point sûr)

> **Epic**: Gestion de partie
> **Status**: Complete
> **Layer**: Core
> **Type**: Logic
> **Estimate**: 6h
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

- [x] Vagues : fin au nettoyage ou à 65 s ; boss à 10:00 et 20:00
- [x] Vies solo (2 réapparitions), invulnérabilité 120 ticks, délai gelé par une offre
- [x] Délais coop (F3) et PVP (F4), série d'éliminations (F5), rage (F7)
- [x] Victoire résolue avant défaite ; défaite d'équipe ; limite dure 40 min
- [x] Choix du point de réapparition sûr déterministe (F6)

---

## Implementation Notes

Module pur `match_math.gd`, constantes du GDD. À déplacer dans match_modes.json (data) à l'intégration. Non branché sur wave_manager.gd.

---

## Files

- src/gameplay/match/match_math.gd
- tests/unit/match/match_math_test.gd

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2, 2026-11-08)

---

## Dependencies

- Depends on: Stats 001, Combat 001
- Unlocks: Story 002, 003
