# Story 001: « Reprendre la partie » en tête du titre et à la Porte de l'Arène

> **Epic**: Menus & interface du hub
> **Status**: [x] Tests passés + captures retenues (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — tests/integration/menus/title_resume_test.gd, tests/unit/ui/launch_model_test.gd ; production/qa/evidence/title-resume-2026-11-11.png, hub-resume-confirm-habillage-2026-11-11.png
> **Layer**: Presentation
> **Type**: UI (+ Integration)
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/menus-et-hub.md` (Core Rule 1, Edge Case « Partie suspendue + Lancer ») ; `profil-et-sauvegarde.md`
(R11, R12, UI Requirements)
**Requirement**: `TR-menus-003` (partiel), `TR-profil-004`

**ADR Governing Implementation**: ADR-0009
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW (Control, Button, focus)

---

## Acceptance Criteria

- [x] CA-02 — Partie suspendue → au titre, « Reprendre la partie » est le **premier** bouton et a le focus, avec héros,
      vague et durée (« Fantassin · vague 7 · 12:34 »).
- [x] Profil R12 — « Jouer » / « Lancer » avec une partie suspendue ouvre une confirmation « La partie suspendue sera
      comptée comme une défaite » ; « Annuler » ne touche à rien. **Écart actuel** : `main_menu._play` et `hub._launch`
      abandonnent la partie suspendue sans confirmation.
- [x] Reprise refusée (fichier abîmé / autre version) → message clair, et le bouton disparaît.
- [x] Captures retenues : `production/qa/evidence/title-resume-2026-11-11.png`, `hub-resume-confirm-2026-11-11.png`.

---

## Implementation Notes

- Modèle pur `LaunchModel.resume_label(info)` et `LaunchModel.needs_overwrite_confirm(has_suspend)` testables sans scène.
- La confirmation est une petite boîte réutilisable (`src/ui/confirm_dialog.gd`, nouveau) pour le titre et le hub.

---

## Files

- src/ui/main_menu.gd, src/levels/hub/hub.gd, src/core/launch_model.gd
- src/ui/confirm_dialog.gd (nouveau)
- tests/unit/ui/launch_model_test.gd (ajouts), tests/integration/menus/title_resume_test.gd (nouveau)

---

## Test Evidence

**Story Type**: UI
**Status**: [x] Tests passés + captures retenues (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — tests/integration/menus/title_resume_test.gd, tests/unit/ui/launch_model_test.gd ; production/qa/evidence/title-resume-2026-11-11.png, hub-resume-confirm-habillage-2026-11-11.png

---

## Dependencies

- Depends on: profil-et-sauvegarde story-003

---

## Completion Notes

- Vérification 2026-11-12 du code livré le 2026-11-11 (commit d166771) : bouton « Reprendre la partie » en tête du titre et
  de la Porte de l'Arène, confirmation `ConfirmDialog` avant « Jouer » / « Lancer », message en cas de refus.
- Écarts corrigés :
  - CA-02 « a le focus » : aucun bouton du titre ne prenait le focus → `main_menu.gd` donne le focus à « Reprendre la
    partie » (sinon « Choisir un héros ») à l'ouverture.
  - Au hub, une reprise refusée laissait le bouton en place → il est retiré (`hub._resume_button`).
- Nouveau test : `tests/integration/menus/title_resume_test.gd` (premier bouton + focus, reprise refusée au hub,
  confirmation avant lancement — « Annuler » ne touche pas la suspension).
- Captures retenues du 2026-11-11 toujours valables (`title-resume-2026-11-11.png`, `hub-resume-confirm-habillage-2026-11-11.png`) :
  la modification du focus n'est visible qu'au contour du bouton.
