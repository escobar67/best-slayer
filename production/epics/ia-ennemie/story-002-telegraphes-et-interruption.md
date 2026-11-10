# Story 002: Télégraphes à graine et interruption

> **Epic**: IA ennemie
> **Status**: Complete
> **Layer**: Feature
> **Type**: Logic
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-10

## Context

**GDD**: `design/gdd/ia-ennemie.md` (Core Rules 2, 6, 7, 9 ; F2 ; CA-01, CA-03)
**Requirement**: `TR-ia-004`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0007 / ADR-0001
**ADR Decision Summary**: variations tirées dans le flux nommé `enemy_ai` ; valeurs dans les données JSON.
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: MEDIUM — logique pure, aucune API moteur

---

## Acceptance Criteria

- [x] **CA-01** — F2 : `prep = max(base × m_affixe × (1 + u), min_telegraph)`, `u` uniforme dans ±`prep_jitter`
      (flux `enemy_ai`), arrondi au tick ; sur 1 000 préparations de chaque type, avec et sans Rapide, aucune n'est sous
      24 ticks et toutes restent dans base × m_affixe × (1 ± 0,15) (à un demi-tick près).
- [x] **CA-03** — R7 : une *Préparation* est annulée (→ *Récupération*) si `K × (1 − kr) ≥ interrupt_threshold` (10) et que
      l'ennemi n'est pas Élite ; un coup 1 ou 2 du combo (K = 4) ne l'interrompt pas ; un Élite n'est jamais interrompu.
      La règle vaut pour tous les types (sauf la mèche du Pétard, voir décision) et émet `interrupted(enemy)`.

---

## Implementation Notes

- Nouveau `src/gameplay/enemies/telegraph.gd` : `prep_duration()` et `interrupts()` purs.
- `enemy_base.prep_time()` délègue à `Telegraph` ; l'interruption quitte `enemy.gd` pour la base.
- Seuil `ai.interrupt_threshold` et drapeau `interruptible` par type dans `enemies.json`.

---

## Files

- src/gameplay/enemies/telegraph.gd (nouveau), enemy_base.gd, enemy.gd
- assets/data/enemies.json
- tests/unit/enemies/telegraph_test.gd, tests/unit/enemies/enemy_interrupt_test.gd (nouveaux)

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-10) — `tests/unit/enemies/telegraph_test.gd` (4 tests dont 1 000 tirages par type × {normal, Élite} × {sans, avec Rapide}), `tests/unit/enemies/enemy_interrupt_test.gd` (7 tests), régression `enemy_data_test.gd::test_each_scene_loads_its_own_type_values`. Suite complète : 280 tests, 0 échec, 1 orphan (préexistant).

---

## Dependencies

- Depends on: production/epics/ia-ennemie/story-001-squelette-commun.md
- Unlocks: story-005

---

## Completion Notes (2026-11-10, session autonome de Claude)

- `src/gameplay/enemies/telegraph.gd` : `prep_duration()` (F2, arrondi au tick, plancher en ticks entiers) et
  `interrupts()` (R7). `enemy_base.prep_time()` délègue ; l'interruption est passée du Rouillard à la base
  (`_take_damage`) et émet `interrupted(enemy)`.
- Données : `ai.interrupt_threshold` = 10, `petard.interruptible` = false.
- **Bug trouvé et corrigé** : `bastion.tscn` et `petard.tscn` n'avaient pas d'`enemy_id` → en jeu, Bastions et Pétards
  prenaient les valeurs du Rouillard (30 PV, 15 dégâts, 0 armure, `kr` 0, mèche = rien de spécifique côté données).
  Ils ont maintenant leurs valeurs du GDD (Bastion 70 PV / 40 armure / `kr` 0,5 ; Pétard 12 PV / 30 dégâts / 6 m/s).
  **Effet visible** : Bastions nettement plus résistants, Pétards plus fragiles et plus rapides. Test de régression vu
  en échec avant correction.
- **Décisions** : (1) la mèche du Pétard n'est pas interruptible : le GDD fait du finisher un moyen de le *repousser*
  dans un groupe, pas de désamorcer la mèche ; (2) un coup entièrement absorbé par le bouclier du Bastion (0 dégât)
  n'interrompt pas — Combat ignore les coups à 0 ; il faut frapper de dos ou de côté ; (3) la tolérance d'arrondi au
  tick (±½ tick) est acceptée dans la borne « base × (1 ± 0,15) » de CA-01 ; avec Rapide, la borne vaut
  base × 0,85 × (1 ± 0,15).
