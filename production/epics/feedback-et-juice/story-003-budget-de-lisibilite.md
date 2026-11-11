# Story 003: Budget de lisibilité et priorités des effets

> **Epic**: Feedback & juice
> **Status**: Complete
> **Layer**: Presentation
> **Type**: Logic
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-11

## Context

**GDD**: `design/gdd/feedback-et-juice.md` (Core Rules 3 priorités, 4 budget ; Formula F1 ; Edge Case « centaine de coups »)
**Requirement**: `TR-feedback-001`, `TR-feedback-003`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0005
**ADR Decision Summary**: service local ; valeurs dans `feedback.json`.
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW — `BaseMaterial3D.render_priority`, `no_depth_test` (stables)

**Control Manifest Rules (Presentation)** : toutes les valeurs d'effets dans `feedback.json`.

---

## Acceptance Criteria

- [x] F1 : charge = Σ poids (P2 = 2, P3 = 1, P4 = 0,5 ; P1 hors budget) ; > 60 → P4 à 50 % ; > 90 → P4 coupés, P3 à
      50 %, chiffres regroupés par 0,5 s ; retour à la normale sous 50 (hystérésis).
- [x] CA-06 (partie logique) : avec un flot continu d'effets (40 ennemis, ultime, explosions), la charge redescend sous
      90 grâce aux réductions ; un P1 reste à 100 %.
- [x] R4 : les anneaux P1 (télégraphes) sont dessinés au-dessus des autres effets (`render_priority` 30, sans test de
      profondeur).
- [x] `Fx.ring` / `Fx.beam` acceptent une priorité (P3 par défaut, aucun appel existant à modifier) ; les chiffres de
      dégâts comptent comme P3.

---

## Implementation Notes

- `src/core/feedback/readability_model.gd` : `register(priority, now_s, duration_s) -> échelle`, `update`, `scale_for`,
  `merge_window`.
- `Feedback.register_effect(priority, duration_s)`, `Feedback.readability_level()` ; `Fx.budget_scale()` consulte
  l'autoload s'il existe (1 sinon : outils, tests).
- Effet réduit : alpha × échelle, durée × lerp(0,5, 1, échelle) ; échelle 0 = non affiché.

---

## Files

- src/core/feedback/readability_model.gd (nouveau)
- src/core/feedback_service.gd, src/core/fx.gd
- tests/unit/feedback/feedback_readability_test.gd (nouveau)

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-11) — `tests/unit/feedback/feedback_readability_test.gd`
(5 tests). Suite complète : 451 tests, 0 échec, 1 orphan (préexistant).
La capture « 40 ennemis + ultime + télégraphe au-dessus » (partie visuelle de CA-06) est faite en story-005.

---

## Dependencies

- Depends on: story-001, story-002
- Unlocks: story-005

---

## Completion Notes (2026-11-11, session autonome de Claude)

- **Décisions** : (1) les P2 (coups reçus, danger au sol) comptent dans la charge mais ne sont jamais réduits — le GDD
  ne réduit que P3/P4 ; (2) de 2 vers 1 il n'y a pas d'étape intermédiaire : on reste au niveau atteint tant que la
  charge ≥ 50, puis retour direct à 0 (hystérésis du GDD) ; (3) les appels existants à `Fx.ring` (héros, boss) sont
  P3 par défaut — à reclasser au fil de l'eau (ex. anneaux de boss en P2).
- Retour arrière : `Feedback.register_effect` renvoyant toujours 1.0 désactive le budget.
