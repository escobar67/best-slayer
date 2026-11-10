# Story 002: Télégraphes à graine et interruption

> **Epic**: IA ennemie
> **Status**: Ready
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

- [ ] **CA-01** — F2 : `prep = max(base × m_affixe × (1 + u), min_telegraph)`, `u` uniforme dans ±`prep_jitter`
      (flux `enemy_ai`), arrondi au tick ; sur 1 000 préparations de chaque type, avec et sans Rapide, aucune n'est sous
      24 ticks et toutes restent dans base × m_affixe × (1 ± 0,15) (à un demi-tick près).
- [ ] **CA-03** — R7 : une *Préparation* est annulée (→ *Récupération*) si `K × (1 − kr) ≥ interrupt_threshold` (10) et que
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
**Status**: [ ] `tests/unit/enemies/telegraph_test.gd`, `tests/unit/enemies/enemy_interrupt_test.gd`

---

## Dependencies

- Depends on: production/epics/ia-ennemie/story-001-squelette-commun.md
- Unlocks: story-005
