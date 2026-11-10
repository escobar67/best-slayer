# Story 004: Plafond d'ennemis vivants et coop (F5, F7, R15)

> **Epic**: Vagues & apparitions
> **Status**: Ready
> **Layer**: Feature
> **Type**: Logic
> **Estimate**: 2h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-10

## Context

**GDD**: `design/gdd/vagues-et-apparitions.md`
**Requirement**: `TR-vagues-003`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0012
**ADR Decision Summary**: plafond global de 60 ennemis
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [ ] CA-06 : plafond solo à 0, 10 et 20 min = 6, 18, 30 ; N = 4 à 20 min = 60 (plafond global)
- [ ] Horde : plafond ×1,5, toujours borné à 60
- [ ] CA-12 : N = 3 à la vague 1 → budget 26,4 et plafond 13 ; l'échelle d'XP d'une gemme est divisée par M(N) = 2,2
- [ ] Le nombre d'apparitions lancées ne dépasse jamais `plafond − vivants − annoncés`

---

## Implementation Notes

`wave_schedule.gd` : `max_alive(t_min, heroes, alive_mult, cfg)`, `spawn_room(...)` ; `wave_composer.coop_scale`. Le directeur passe `xp_scale = palier / M(N)`.

---

## Files

- src/gameplay/waves/wave_schedule.gd
- src/gameplay/waves/wave_manager.gd
- tests/unit/waves/wave_schedule_cap_test.gd

---

## Test Evidence

**Story Type**: Logic
**Status**: [ ] Tests à écrire

---

## Dependencies

- Depends on: Story 001
- Unlocks: Story 006
