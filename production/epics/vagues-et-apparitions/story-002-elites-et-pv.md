# Story 002: Élites, affixes et montée des PV (F3, R5, R12)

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

**ADR Governing Implementation**: ADR-0007 / ADR-0003
**ADR Decision Summary**: Élites et affixes tirés dans `spawns` ; vie et mort restent dans les composants de l'ennemi
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] CA-04 : sur 10 000 vagues 10 en solo, moyenne d'Élites 0,72 ± 0,02, aucune aux vagues 1 et 2
- [x] CA-04 : chaque Élite a au moins 60 % des ennemis normaux de la file devant elle (40 derniers pourcents), sauf Chasse à l'Élite où elles ouvrent la file
- [x] Chaque Élite a un type débloqué et un affixe tiré dans `spawns`
- [x] CA-11 : multiplicateur de PV = 1 + `health_growth_per_wave` × (w − 1), Élites comprises avant leur ×5 (valeur du GDD 0,12 → 66 / 330 PV ; valeur des données 0,45)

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
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-10) — tests/unit/waves/wave_composer_elites_test.gd (8 tests) ; suite complète 270 tests, 0 échec

---

## Dependencies

- Depends on: Story 001
- Unlocks: —

---

## Completion Notes (2026-11-10, session autonome de Claude)

- `wave_composer.gd` : `elite_expectation` (F3 × M(N)), `elite_count` (⌊e⌋ + une avec la probabilité e − ⌊e⌋, flux `spawns`), `insert_elites` (rang tiré parmi les ennemis normaux, ≥ ⌈60 %⌉ des normaux devant chaque Élite ; Chasse à l'Élite en tête), `health_multiplier` (R12).
- `wave_manager.gd` : `_spawn_enemy` utilise `WaveComposer.health_multiplier`.
- **Écart corrigé** : le prototype insérait les Élites une à une dans la file déjà agrandie, ce qui pouvait placer une Élite avant les 60 % des ennemis normaux quand plusieurs Élites tombaient ; le rang est maintenant compté sur les seuls ennemis normaux (critère CA-04 formulé ainsi dans le test). Réglage `elite_tail_share = 0.4` dans `arena_waves.json`.
- **Écart GDD ↔ données signalé (non tranché ici)** : le GDD (R12, CA-11) donne 0,12 de croissance des PV par vague (Rouillard de la vague 11 = 66 PV, Élite 330) ; `arena_waves.json` contient 0,45 depuis le rééquilibrage du 2026-11-10 décidé par Juan David (165 PV, Élite 825). Le code suit les données ; CA-11 est vérifié avec la valeur du GDD comme cas limite et la formule avec la valeur des données. Le GDD devrait être mis à jour (Tuning Knobs, R12, CA-11).
- Ordre des tirages : affixes et types triés avant `pick` pour que l'ordre des clés JSON ne change pas le résultat.
