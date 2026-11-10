# Story 003: Ciblage par menace (coop) et absence de cible

> **Epic**: IA ennemie
> **Status**: Complete
> **Layer**: Feature
> **Type**: Logic
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-10

## Context

**GDD**: `design/gdd/ia-ennemie.md` (Core Rules 4, 5 ; F1 ; Edge Cases « Aucun héros ciblable », « Héros invulnérable à
l'apparition » ; CA-04, CA-05)
**Requirement**: `TR-ia-005`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0002
**ADR Decision Summary**: les ennemis lisent les héros vivants par le contexte de partie (`MatchContext.living_heroes()`),
jamais par un groupe global.
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW — logique pure

---

## Acceptance Criteria

- [x] **CA-04** — F1 : `s_i = d_i − threat_bonus × h_i` (6 m si le héros a frappé l'ennemi dans les 3 dernières s) ; la
      cible est le plus petit `s_i`, égalité → plus petit emplacement. A à 5 m, B à 9 m qui a frappé il y a 1 s → B ;
      1 s plus tard A frappe aussi → pas de changement avant 2 s (hystérésis : `s_nouveau < s_actuel − 2` et 2 s depuis
      le dernier changement).
- [x] **CA-05** — R4 : si la cible n'est plus ciblable (morte, en réapparition), changement immédiat ; sans héros
      ciblable, l'ennemi revient vers le centre de l'arène et n'attaque pas (une préparation en cours passe en
      *Récupération*), puis reprend au retour d'un héros.
- [x] Un héros invulnérable (apparition) reste ciblable.
- [x] Les héros sont lus par `MatchServer.living_heroes()` (injectable), le groupe `player` ne sert que de secours hors
      partie (scènes de test).
- [x] La gemme et `on_enemy_killed` vont au héros qui a porté le coup fatal (et non à la cible courante).

---

## Implementation Notes

- Nouveau `src/gameplay/enemies/target_selector.gd` (RefCounted, une instance par ennemi, horloge injectée).
- `enemy_base.gd` : `match_context` injectable, `_refresh_target()` aux ticks de décision, `record_hit` dans `on_damage`,
  `killer` mémorisé.
- Réglages dans `enemies.json` → `ai.targeting`.

---

## Files

- src/gameplay/enemies/target_selector.gd (nouveau), enemy_base.gd
- assets/data/enemies.json
- tests/unit/enemies/target_threat_test.gd, tests/unit/enemies/target_valid_test.gd (nouveaux)

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-10) — `tests/unit/enemies/target_threat_test.gd` (6 tests, exemple du GDD et hystérésis), `tests/unit/enemies/target_valid_test.gd` (4 tests, dont retour au centre sans attaque en jeu réel). Suite complète : 290 tests, 0 échec, 1 orphan (préexistant).

---

## Dependencies

- Depends on: production/epics/ia-ennemie/story-001-squelette-commun.md
- Unlocks: story-006

---

## Completion Notes (2026-11-10, session autonome de Claude)

- `src/gameplay/enemies/target_selector.gd` : F1 (score, fenêtre de menace, hystérésis marge + délai, égalité →
  plus petit emplacement), changement immédiat si la cible n'est plus ciblable, -1 sans héros. Horloge injectée.
- `enemy_base.gd` : `match_context` injectable (sinon `MatchServer` trouvé parmi les ancêtres, sinon groupe `player`
  hors partie), `living_heroes()`, `_find_target()` par menace, re-ciblage aux ticks de décision (20 Hz) et dès que la
  cible disparaît, `ai_clock()` (ticks vécus / 60), `record_hit` à chaque coup d'un héros, `_no_target()` (retour au
  centre `ai.arena_center`, préparation abandonnée → Récupération).
- **Correction** : la gemme restait au sol, mais `on_enemy_killed` (charge d'ultime, Vampire, Sablier) était appelé sur
  la *cible courante* ; il l'est maintenant sur le héros qui a porté le coup fatal (`killer`). Identique en solo.
- Données : `ai.targeting` (6 m / 3 s / 2 m / 2 s), `ai.arena_center`, `ai.home_stop_distance`.
- **Décisions** : (1) l'acquisition initiale compte comme un changement (verrou de 2 s dès la première cible) ;
  (2) un héros invulnérable reste ciblable (seul `_dead` exclut) ; (3) le signal `died(enemy)` garde sa signature
  (connecté par `wave_manager.gd` et `hud_extra.gd`, hors périmètre) : le tueur est exposé par la propriété `killer`
  au lieu de `died(enemy, killer)` du GDD ; (4) les boss héritent du ciblage par menace (le GDD Boss réutilise le
  squelette).
- Hors périmètre, non modifié : `wave_manager.gd` garde son propre `_living_heroes()` par groupe.
