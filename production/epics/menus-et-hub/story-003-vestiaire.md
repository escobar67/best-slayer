# Story 003: Vestiaire — héros débloqués et verrouillés

> **Epic**: Menus & interface du hub
> **Status**: Ready — implémentation en attente de l'accord de Juan David (modifie `hub.gd`, `launch_model.gd`)
> **Layer**: Presentation
> **Type**: Logic + UI
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-11

## Context

**GDD**: `design/gdd/menus-et-hub.md` (Core Rule 4) ; `profil-et-sauvegarde.md` (R3 `unlocks`, `is_unlocked`)

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [ ] CA-04 — Un héros verrouillé sélectionné affiche sa condition de déblocage et ne peut pas être choisi.
- [ ] La liste vient de `assets/data/heroes/` ; l'état débloqué vient de `ProfileService.is_unlocked(id)`.
- [ ] Le héros choisi devient le héros du hub et de la prochaine partie (mémorisé dans le profil, pas une puissance).
- [ ] La station s'appelle « Vestiaire » (le prototype affiche « GARDE-ROBE »).
- [ ] Capture retenue `production/qa/evidence/locker-2026-11-11.png`.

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
**Status**: [ ] Tests ; [ ] capture

---

## Dependencies

- Depends on: profil-et-sauvegarde story-001 (`is_unlocked`)
