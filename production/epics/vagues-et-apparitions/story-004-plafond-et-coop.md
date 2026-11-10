# Story 004: Plafond d'ennemis vivants et coop (F5, F7, R15)

> **Epic**: Vagues & apparitions
> **Status**: Complete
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

- [x] CA-06 : plafond solo à 0, 10 et 20 min = 6, 18, 30 ; N = 4 à 20 min = 60 (plafond global)
- [x] Horde : plafond ×1,5, toujours borné à 60
- [x] CA-12 : N = 3 à la vague 1 → budget 26,4 et plafond 13 ; l'échelle d'XP d'une gemme est divisée par M(N) = 2,2
- [x] Le nombre d'apparitions lancées ne dépasse jamais `plafond − vivants − annoncés`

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
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-10) — tests/unit/waves/wave_schedule_cap_test.gd (6 tests) ; suite complète 281 tests, 0 échec

---

## Dependencies

- Depends on: Story 001
- Unlocks: Story 006

---

## Completion Notes (2026-11-10, session autonome de Claude)

- `wave_schedule.gd` : `max_alive(t_min, heroes, alive_mult, cfg)` (F5 × M(N) × multiplicateur de la vague spéciale, borné à `max_alive_cap`), `spawn_room(cap, alive, announced)`, `xp_scale(tier, heroes, cfg)`.
- `wave_manager.gd` : `max_alive()` et la place disponible des groupes délèguent ; `_spawn_enemy` passe `xp_scale = palier / M(N)` (F7, GDD XP & niveaux).
- **Écart corrigé** : les gemmes n'étaient pas divisées par M(N) en coop.
- **Limite connue (hors périmètre)** : `enemy_base.gd` arrondit `xp × xp_scale` à l'entier (`roundi`) ; en coop, une gemme de Rouillard (2 XP) vaut 2 / 2,2 ≈ 0,9 → 1. La division exacte « 1/2,2 » de CA-12 est vérifiée sur l'échelle, pas sur la gemme. Corriger demanderait de toucher `src/gameplay/enemies/` (autre agent) ou de rendre les gemmes fractionnaires : à trancher avec XP & niveaux.
- Le nombre de héros `N` reste lu dans le groupe `player` (solo = 1) ; la coop réseau n'existe pas encore.
- Le test « plafond jamais dépassé » est une simulation pure ; la vérification dans l'arène réelle (vivants + annonces ≤ plafond) est faite dans la story 006.
