# Story 001: Arrêt sur image et secousse — modèles purs et données

> **Epic**: Feedback & juice
> **Status**: Complete
> **Layer**: Presentation
> **Type**: Logic
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-11

## Context

**GDD**: `design/gdd/feedback-et-juice.md` (Core Rules 1, 6, 7, 10 ; Formulas F2, F3 ; Tuning Knobs)
**Requirement**: `TR-feedback-001`, `TR-feedback-002`, `TR-feedback-003`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0005 (feedback visuel local), ADR-0001 (données JSON)
**ADR Decision Summary**: `Feedback` (autoload) purement visuel et local ; l'arrêt sur image fige l'affichage des nœuds
concernés, jamais `Engine.time_scale` ; arrêts prolongés au plus long, plafond 120 ms/s dans `feedback.json`.
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW — aucune API post-cutoff (Node3D.top_level, Camera3D.rotation_degrees)

**Control Manifest Rules (Presentation)** : jamais `Engine.time_scale` en jeu ; jamais d'écriture dans la simulation ;
toutes les valeurs dans `feedback.json`.

---

## Acceptance Criteria

- [x] CA-02 : un arrêt de 90 ms puis un de 45 ms 20 ms plus tard gèlent 90 ms au total ; 10 finishers en 1 s ne gèlent
      pas plus de 120 ms (seule la partie réellement ajoutée au gel consomme le budget glissant).
- [x] CA-03 : 5 coups reçus d'affilée → trauma ≤ 1,0 ; retour à 0 en ≤ 0,4 s ; réglage 0 % → décalage nul.
- [x] F2 : décalage = trauma² × 0,35 m × réglage ; bruit lisse sur 2 axes + roulis ≤ 2° ; décroissance 2,5/s.
- [x] R9 (préparation de CA-08) : `Feedback.shake(trauma, source)` ignore les secousses causées par un héros non local.
- [x] R1 : lint — aucun fichier de présentation n'écrit `Engine.time_scale`, n'applique de dégâts ni ne tire dans un
      flux de hasard de gameplay.
- [x] R10 : durées, trauma, couleurs, seuils (budget, regroupement, photosensibilité) dans `assets/data/feedback.json`.

---

## Implementation Notes

- `src/core/feedback/hitstop_model.gd` : `request(now_ms, duration_ms)` renvoie les ms ajoutées ; horloge injectée.
- `src/core/feedback/shake_model.gd` : trauma, `offset(t, réglage)` à base de sinus (aucun tirage aléatoire).
- `feedback_service.gd` : utilise `HitstopModel` (tous les nœuds gelés se libèrent ensemble à `end_ms`), ajoute
  `trauma(kind)`, `shake(amount, source)`, `hitstop_ticks(ticks, nodes)` (Combat F9 en ticks), `local_hero()` et
  applique le **roulis** de caméra (F2) dérivé du trauma du héros local.

---

## Files

- src/core/feedback/hitstop_model.gd, src/core/feedback/shake_model.gd (nouveaux)
- src/core/feedback_service.gd
- assets/data/feedback.json
- tests/unit/feedback/feedback_hitstop_test.gd, feedback_shake_test.gd, feedback_purity_test.gd (nouveaux)

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-11) — `tests/unit/feedback/feedback_hitstop_test.gd`
(6 tests), `feedback_shake_test.gd` (5), `feedback_purity_test.gd` (3). Suite complète : 437 tests, 0 échec, 1 orphan (préexistant).

---

## Dependencies

- Depends on: —
- Unlocks: story-002, story-003, story-004, story-005

---

## Completion Notes (2026-11-11, session autonome de Claude)

- **Décisions** : (1) le budget ne compte que l'extension réelle du gel (un arrêt déjà couvert ne coûte rien) — plus
  fidèle à F3 que l'ancien code qui comptait la durée demandée ; (2) le héros (`player.gd`, autre équipe) garde ses
  décalages h/v de secousse ; le service ajoute seulement le roulis ≤ 2° en lisant `_shake` et `shake_strength` du
  héros local (lecture seule). Retour arrière : supprimer `_apply_roll` dans `feedback_service.gd`.
- Écart restant : `player.gd` appelle encore `add_shake` directement ; migrer ses appels vers `Feedback.shake()` quand
  l'équipe joueur le permettra (CA-08 complet en multijoueur, Alpha).
