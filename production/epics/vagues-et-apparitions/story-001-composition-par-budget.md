# Story 001: Composition par budget de points (F1, F2, R3, R4)

> **Epic**: Vagues & apparitions
> **Status**: Ready
> **Layer**: Feature
> **Type**: Logic
> **Estimate**: 4h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-10

## Context

**GDD**: `design/gdd/vagues-et-apparitions.md`
**Requirement**: `TR-vagues-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0007 / ADR-0001
**ADR Decision Summary**: flux `waves` dérivé par SHA-256 ; valeurs dans `arena_waves.json`
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [ ] CA-01 : budget solo des vagues 1, 8 et 20 = 12 ; 21,1 ; 36,7 (F1)
- [ ] CA-02 : sur 1 000 compositions de la vague 10, coût total ≤ budget et > budget − 1, aucune part au-dessus de sa limite (35 / 25 / 25 %), chaque type débloqué présent au moins une fois
- [ ] CA-03 : aucun Cracheur à la vague 1, aucun Pétard avant la 4, aucun Bastion avant la 6 (R3)
- [ ] Vagues spéciales : Horde = Rouillards et Pétards seulement, budget ×1,3 ; Feu d'artifice ≈ 60 % du budget en Pétards (sans dépasser), le reste en Rouillards ; Garde = budget ×0,9, ≤ 50 % Bastions, le reste en Cracheurs ; Chasse = budget ×0,5
- [ ] Composition et mélange tirés dans le seul flux `waves` (mélange de Fisher–Yates sur `int_range`, aucun `shuffle()`)

---

## Implementation Notes

Extraire l'achat de `wave_manager.gd` dans `src/gameplay/waves/wave_composer.gd` (fonctions statiques pures, config et flux injectés). `WaveManager.compose_wave(w, special, heroes)` reste l'API utilisée par les tests d'équilibrage et délègue au module.

---

## Files

- src/gameplay/waves/wave_composer.gd
- src/gameplay/waves/wave_manager.gd
- assets/data/arena_waves.json
- tests/unit/waves/wave_composer_budget_test.gd

---

## Test Evidence

**Story Type**: Logic
**Status**: [ ] Tests à écrire

---

## Dependencies

- Depends on: —
- Unlocks: Story 002, 003
