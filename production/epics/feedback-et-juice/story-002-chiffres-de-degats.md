# Story 002: Chiffres de dégâts colorés par type et regroupés

> **Epic**: Feedback & juice
> **Status**: Complete
> **Layer**: Presentation
> **Type**: Logic (+ capture Visual)
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-11

## Context

**GDD**: `design/gdd/feedback-et-juice.md` (Core Rules 2 — chiffres, 5 — regroupement ; Edge Cases « centaine de coups »)
**Requirement**: `TR-feedback-001`, `TR-feedback-003`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0005
**ADR Decision Summary**: `Feedback.number(pos, amount, type, crit)` — effet local, aucune écriture dans la simulation.
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW — Label3D, Tween (stables)

**Control Manifest Rules (Presentation)** : valeurs (couleurs, fenêtre, tailles) dans `feedback.json` ; couleurs du
art bible §4 (orange `#FF8A1F`, bleu `#3FA8FF`, violet `#9B4DFF`).

---

## Acceptance Criteria

- [x] CA-04 : feu orange, foudre bleu, faille violet, critique physique jaune avec « ! » ; physique blanc ; gris
      (`#9AA0A6`) si les dégâts finaux sont < 50 % des dégâts bruts (armure, bouclier du Bastion).
- [x] CA-05 : 8 coups sur la même cible en 0,2 s → un seul chiffre affichant la somme ; il grossit à chaque coup ajouté
      (+8 %/coup, plafond ×1,6) et repousse sa disparition.
- [x] Les ennemis (`enemy_base.gd`) passent par `Feedback.number(...)` avec le type et les dégâts bruts du paquet.
- [x] Aucun tirage aléatoire : le léger décalage horizontal des chiffres dépend de l'identifiant de la cible.

---

## Implementation Notes

- `src/core/feedback/damage_number_model.gd` : `add(target_id, now_s, amount, crit)`, `color_for`, `is_reduced`,
  `raw_damage` (mêmes étapes que CombatMath F1 avant résistance/armure), `text_for`.
- `feedback_service.gd` : `number(target, pos, amount, type, crit, raw)`, `merge_window()` (élargie par le budget de
  lisibilité, story-003), `number_scale()` (réglage d'accessibilité, story-004).
- `Fx.damage_number` reste disponible (rétrocompatibilité) mais n'est plus appelé.

---

## Files

- src/core/feedback/damage_number_model.gd (nouveau)
- src/core/feedback_service.gd, src/gameplay/enemies/enemy_base.gd (appel unique remplacé)
- tests/unit/feedback/feedback_number_test.gd (nouveau)
- tools/qa/capture_feedback.gd (nouveau)

---

## Test Evidence

**Story Type**: Logic + Visual
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-11) — `tests/unit/feedback/feedback_number_test.gd`
(9 tests dont un sur le service : 8 coups → 1 seul Label3D « 40 »). Suite complète : 446 tests, 0 échec, 1 orphan (préexistant).
**Capture** : `production/qa/evidence/feedback-numbers-2026-11-11.png` (caméra de jeu, arène) — de gauche à droite :
« 20 » blanc (physique), « 24 » orange (feu), « 62 » bleu plus gros (foudre, 8 coups regroupés), « 20 » violet (faille),
« 40! » jaune (critique). Reproduire :
`xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 -s res://tools/qa/capture_feedback.gd -- numbers`

---

## Dependencies

- Depends on: story-001
- Unlocks: story-003 (fenêtre élargie), story-004 (taille des chiffres)

---

## Completion Notes (2026-11-11, session autonome de Claude)

- **Décisions** : (1) critique prioritaire sur « réduit », lui-même prioritaire sur le type ; (2) un chiffre regroupé
  reste « critique » si l'un des coups l'était ; (3) seuil « fortement réduit » = 50 % (`numbers.reduced_ratio`).
- À regarder en jeu (Juan David) : arène, frapper un groupe avec le combo puis la lame — un chiffre par ennemi qui
  grossit, pas de pluie de chiffres ; les coups sur le bouclier du Bastion en gris.
