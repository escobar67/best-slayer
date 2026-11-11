# Story 003: Tirage du type de vague (F4)

> **Epic**: Vagues & apparitions
> **Status**: Complete
> **Layer**: Feature
> **Type**: Logic
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-10

## Context

**GDD**: `design/gdd/vagues-et-apparitions.md`
**Requirement**: `TR-vagues-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0007
**ADR Decision Summary**: type de vague tiré dans `waves`
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] CA-05 : sur 10 000 parties simulées (boss après les vagues 8 et 16), jamais deux spéciales d'affilée
- [x] CA-05 : jamais 6 normales d'affilée à partir de la vague 4 (hors vague d'après-boss, forcée normale)
- [x] CA-05 : jamais de spéciale avant la vague 4 ni juste après un boss
- [x] Le type est tiré uniformément parmi les spéciales dont la condition est remplie (Horde ≥ 4, Feu d'artifice = Pétards débloqués, Garde = Bastions débloqués, Chasse ≥ 6)
- [x] La vague qui suit un boss de mi-parcours est signalée au tirage (`after_boss`)

---

## Implementation Notes

`src/gameplay/waves/wave_schedule.gd` : `pick_special(w, state, after_boss, cfg, rng)` avec un état explicite `{normal_streak, last_special}` (sauvegardé à la suspension).

---

## Files

- src/gameplay/waves/wave_schedule.gd
- src/gameplay/waves/wave_manager.gd
- assets/data/arena_waves.json
- tests/unit/waves/wave_schedule_special_test.gd

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-10) — tests/unit/waves/wave_schedule_special_test.gd (5 tests, 10 000 parties simulées) ; suite complète 275 tests, 0 échec

---

## Dependencies

- Depends on: Story 001
- Unlocks: Story 006

---

## Completion Notes (2026-11-10, session autonome de Claude)

- `src/gameplay/waves/wave_schedule.gd` (nouveau) : `new_special_state`, `eligible_specials`, `pick_special(w, state, after_boss, cfg, rng)`. Le fichier contient aussi les fonctions du plafond (story 004), branchées dans la story suivante.
- `wave_manager.gd` : `_pick_special` délègue ; l'état F4 est un Dictionary `_special_state` ; `_after_boss` est levé à la mort d'un boss de mi-parcours et consommé par la vague suivante ; tous deux sont sauvegardés à la suspension (`after_boss` ajouté au fichier de suspension, lecture tolérante si absent).
- **Écarts corrigés** : (1) le prototype comptait la série de normales dès la vague 1, ce qui forçait une spéciale dès la vague 6 ; la série ne compte plus qu'à partir de `special_from_wave` (4), d'où au plus 5 normales comptées d'affilée. (2) La vague qui suit un boss pouvait être spéciale ; elle est maintenant toujours normale.
- **Décision (contradiction interne de F4/CA-05)** : si la garantie tombe sur la vague d'après-boss, cette vague reste normale et **ne compte pas** dans la série ; la spéciale garantie arrive à la vague suivante. Le test CA-05 compte donc les séries hors vague d'après-boss.
- `arena_waves.json` : Horde `min_wave = 4` (fait en story 001).
- Mesure : ~3,3 vagues spéciales par partie de 20 vagues (10 000 parties simulées).
