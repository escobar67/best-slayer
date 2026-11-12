# Story 004: Bandes de stats par rôle et score de puissance

> **Epic**: Héros & compétences
> **Status**: Complete (avec un écart d'équilibre à arbitrer : Brèche)
> **Layer**: Feature
> **Type**: Logic
> **Estimate**: 2h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/heros-et-competences.md` — Core Rules R6, R7 ; tableau « Bandes de stats par rôle » ; Formula F1 ; CA-09, CA-10
**Requirement**: — (règles de données)

**ADR Governing Implementation**: ADR-0003 (valeurs dans les données)
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] CA-10 : chaque `heroes/<id>.json` est dans les bandes de son rôle (`role_id`) ; une stat hors bande est signalée avec le héros et la stat
- [x] Bandes et réglages de F1 dans les données (`assets/data/heroes/roles.json`, déclaré dans le manifeste)
- [x] F1 : EHP suit Combat F1 (constantes de `combat_math.gd`) ; le Fantassin vaut exactement 1 ; le bonus de contrôle multiplie
- [~] CA-09 : P ∈ [0,95 ; 1,05] — Fantassin 1,00, Demain-9 ≈ 1,02, Sévère ≈ 1,02 ; **Brèche ≈ 1,36, hors fenêtre** (liste d'attente explicite dans le test)

---

## Implementation Notes

`HeroPower` (pur) : `role_violations`, `effective_health`, `rotation_dps`, `power_score`, `in_band`.
Rotation de référence (10 s, une cible, sans ultime ni objet) : combo enchaîné sans pause à partir des phases en ticks,
critique moyen, compétence lancée dès sa recharge. Les touches par lancer de compétence sont déclarées dans le bloc
`balance` de chaque fiche (estimation lue dans le kit : lame aller + retour = 2, deux remparts = 2, retour de Demain-9
sur cible marquée = 1 + 12, sceau = 3 pulsations + détonation 26).

---

## Files

- src/gameplay/player/hero_power.gd (nouveau)
- assets/data/heroes/roles.json (nouveau), assets/data/data_manifest.json (domaine `hero_roles`), assets/data/heroes/*.json (bloc `balance`)
- tests/unit/heroes/heroes_balance_test.gd

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — 7 tests unitaires

---

## Dependencies

- Depends on: story-002 (`role_id`)
- Unlocks: —

---

## Completion Notes (2026-11-12, session autonome de Claude)

- **À arbitrer par Juan David — Brèche hors fenêtre F1** : 165 PV et 32 armure donnent des PV effectifs ×1,98 alors
  que son DPS de rotation (≈ 63) dépasse celui du Fantassin (≈ 54). Pour revenir à P ≤ 1,05 sans bonus de contrôle,
  il faudrait diviser son DPS de rotation par ~1,9, ou baisser nettement ses PV/armure (mais la bande Rempart impose
  160 PV et 30 armure minimum). Rien n'a été modifié : son comportement en jeu est inchangé. Le test garde Brèche
  dans `KNOWN_OUT_OF_BAND` et échouera si un autre héros sort de la fenêtre ou si Brèche y revient.
- **Erreur de calcul dans le GDD** (F1, exemple) : Rempart 180 PV / 35 armure → EHP ≈ **243** par la formule, pas 277.
- Le DPS de rotation est une estimation tirée des données (pas une mesure en jeu) ; les conditions de combat réelles
  (portée, déplacement, cibles multiples) ne sont pas modélisées. Le bonus de contrôle vaut 0 pour tous (question
  ouverte n° 1 du GDD).
