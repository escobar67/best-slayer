# Story 002: Élites, affixes et montée des PV (F3, R5, R12)

> **Epic**: Vagues & apparitions
> **Status**: Ready
> **Layer**: Feature
> **Type**: Logic
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-10

## Context

**GDD**: `design/gdd/vagues-et-apparitions.md`
**Requirement**: `TR-vagues-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0007 / ADR-0003
**ADR Decision Summary**: Élites et affixes tirés dans `spawns` ; vie et mort restent dans les composants de l'ennemi
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [ ] CA-04 : sur 10 000 vagues 10 en solo, moyenne d'Élites 0,72 ± 0,02, aucune aux vagues 1 et 2
- [ ] CA-04 : chaque Élite a au moins 60 % des ennemis normaux de la file devant elle (40 derniers pourcents), sauf Chasse à l'Élite où elles ouvrent la file
- [ ] Chaque Élite a un type débloqué et un affixe tiré dans `spawns`
- [ ] CA-11 : multiplicateur de PV = 1 + `health_growth_per_wave` × (w − 1), Élites comprises avant leur ×5 (valeur du GDD 0,12 → 66 / 330 PV ; valeur des données 0,45)

---

## Implementation Notes

`wave_composer.gd` : `elite_expectation`, `elite_count`, insertion par rang parmi les ennemis normaux, `health_multiplier`.

---

## Files

- src/gameplay/waves/wave_composer.gd
- src/gameplay/waves/wave_manager.gd
- tests/unit/waves/wave_composer_elites_test.gd

---

## Test Evidence

**Story Type**: Logic
**Status**: [ ] Tests à écrire

---

## Dependencies

- Depends on: Story 001
- Unlocks: —
