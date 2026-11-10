# Story 001: Composition par budget de points (F1, F2, R3, R4)

> **Epic**: Vagues & apparitions
> **Status**: Complete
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

- [x] CA-01 : budget solo des vagues 1, 8 et 20 = 12 ; 21,1 ; 36,7 (F1)
- [x] CA-02 : sur 1 000 compositions de la vague 10, coût total ≤ budget et > budget − 1, aucune part au-dessus de sa limite (35 / 25 / 25 %), chaque type débloqué présent au moins une fois
- [x] CA-03 : aucun Cracheur à la vague 1, aucun Pétard avant la 4, aucun Bastion avant la 6 (R3)
- [x] Vagues spéciales : Horde = Rouillards et Pétards seulement, budget ×1,3 ; Feu d'artifice ≈ 60 % du budget en Pétards (sans dépasser), le reste en Rouillards ; Garde = budget ×0,9, ≤ 50 % Bastions, le reste en Cracheurs ; Chasse = budget ×0,5
- [x] Composition et mélange tirés dans le seul flux `waves` (mélange de Fisher–Yates sur `int_range`, aucun `shuffle()`)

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
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-10) — tests/unit/waves/wave_composer_budget_test.gd (8 tests) ; suite complète 262 tests, 0 échec

---

## Dependencies

- Depends on: —
- Unlocks: Story 002, 003

---

## Completion Notes (2026-11-10, session autonome de Claude)

- `src/gameplay/waves/wave_composer.gd` (nouveau) : `budget`, `coop_scale`, `is_unlocked`, `unlocked_types`, `cost_of`, `compose`, achat pondéré `_buy`, achat à quota `_buy_with_quota`, mélange de Fisher–Yates sur `int_range` (aucun appel nommé `shuffle`, le compte du lint RNG pour `wave_manager.gd` tombe de 1 à 0). Config et flux injectés : testable sans scène.
- `wave_manager.gd` : `budget`, `coop_scale`, `_is_unlocked` et `compose_wave` délèguent au module (API inchangée pour `tests/balance/*`).
- `arena_waves.json` : `specials.horde.min_wave = 4` (condition du GDD rendue explicite), `elite_tail_share = 0.4` (utilisé par la story 002).
- **Écart corrigé (Feu d'artifice, Garde)** : le prototype mettait la part du type favori à 100 % et triplait son poids, ce qui ne respectait pas « 60 % en Pétards, le reste en Rouillards » / « 50 % Bastions, 50 % Cracheurs ». Décision : quota déterministe = ⌊part × budget / coût⌋ unités du type favori (jamais au-dessus de la part), puis le reste acheté au hasard parmi les autres types de la vague spéciale. Pour la Garde, le reste est en Cracheurs (coût 1,5) : jusqu'à 1,5 point peut être perdu au lieu de < 1.
- **Interprétation** : les parts max de R4 ne s'appliquent qu'aux vagues qui gardent le tirage normal (normales et Chasse à l'Élite) ; la Horde a ses propres types sans parts.
- Le code des Élites a été déplacé dans le même module à cette étape (sa remise aux règles est la story 002).
