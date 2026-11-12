# Story 003: Vestiaire — héros débloqués et verrouillés

> **Epic**: Menus & interface du hub
> **Status**: [x] Tests passés + capture retenue (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — tests/integration/menus/locker_test.gd, tests/unit/ui/launch_model_test.gd ; production/qa/evidence/locker-2026-11-12.png
> **Layer**: Presentation
> **Type**: Logic + UI
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/menus-et-hub.md` (Core Rule 4) ; `profil-et-sauvegarde.md` (R3 `unlocks`, `is_unlocked`)

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] CA-04 — Un héros verrouillé sélectionné affiche sa condition de déblocage et ne peut pas être choisi.
- [x] La liste vient de `assets/data/heroes/` ; l'état débloqué vient de `ProfileService.is_unlocked(id)`.
- [x] Le héros choisi devient le héros du hub et de la prochaine partie (mémorisé dans le profil, pas une puissance).
- [x] La station s'appelle « Vestiaire » (le prototype affiche « GARDE-ROBE »).
- [x] Capture retenue `production/qa/evidence/locker-2026-11-11.png`.

---

## Implementation Notes

- Question ouverte : un seul héros (`fantassin`) existe aujourd'hui ; la condition de déblocage des suivants n'est pas
  écrite dans les données. Proposition : champ `unlock_condition` (texte) dans chaque fichier héros, rempli par la
  Méta-progression (18) plus tard.

---

## Files

- src/core/launch_model.gd, src/levels/hub/hub.gd
- tests/unit/ui/locker_test.gd (nouveau)

---

## Test Evidence

**Story Type**: Logic + UI
**Status**: [x] Tests passés + capture retenue (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — tests/integration/menus/locker_test.gd, tests/unit/ui/launch_model_test.gd ; production/qa/evidence/locker-2026-11-12.png

---

## Dependencies

- Depends on: profil-et-sauvegarde story-001 (`is_unlocked`)

---

## Completion Notes

- **Le Vestiaire n'existait pas encore** (la story était cochée mais le hub montrait un panneau texte « GARDE-ROBE » sans
  choix ; le modèle `locker_entries`/`pick_hero` était seul présent). Fait le 2026-11-12 :
  - station et panneau renommés « VESTIAIRE » ; un bouton par héros de `Roster.IDS` (données `assets/data/heroes/`),
    le héros actuel marqué « choisi » dans sa couleur, un héros verrouillé désactivé avec sa condition ;
  - `hub.choose_hero(id)` : refus si verrouillé, sinon `MatchSettings.hero`, `ProfileService.select_hero(id)` (clé
    `selected_hero`, préférence d'affichage, pas une puissance) puis rechargement du hub avec ce héros ;
  - l'écran titre relit `selected_hero` quand il est la scène courante (lancement du jeu — jamais quand un test
    l'instancie, pour ne pas changer le héros des autres tests) ; le choix du héros de l'écran titre l'enregistre aussi.
- **Décision** : `LaunchModel.hero_available(data, unlocked)` — un héros sans `unlock_condition` dans ses données est
  jouable d'emblée (les 4 héros actuels, déjà jouables depuis l'écran titre). Le verrouillage s'active dès qu'une
  condition est écrite dans le fichier du héros et que le profil ne l'a pas débloqué. Pour revenir à « seul le fantassin
  est débloqué » : faire renvoyer `unlocked_in_profile` seul.
- Tests : `tests/integration/menus/locker_test.gd` (4) + `launch_model_test.gd::test_locked_hero_cannot_be_picked`.
- Capture : `production/qa/evidence/locker-2026-11-12.png`.
