# Story 004: Écran de fin, hub (Tableau des records, panneau Maîtrise) et Vestiaire

> **Epic**: Méta-progression
> **Status**: Complete
> **Layer**: Presentation
> **Type**: UI
> **Estimate**: 3h
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/meta-progression.md` — UI Requirements ; Game Feel ; Core Rules 4, 5 ; Visual/Audio Requirements
**ADR Governing Implementation**: ADR-0014 (textes via `tr()` et `assets/i18n/fr.po`)
**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] Écran de fin : PM gagnés, objectifs accomplis, barre de rang, bandeau « Débloqué : … » ; rien pendant le combat
- [x] Hub : rang de maîtrise dans le Tableau des records ; panneau « Maîtrise » avec les 3 objectifs actifs, les déblocages récents et le titre équipé
- [x] Titre équipable (bouton « Changer de titre », mémorisé dans le profil, refusé si le titre n'est pas possédé)
- [x] Vestiaire : avec `unlock_all_heroes` à `true` (réglage livré) les 4 héros sont jouables ; à `false` les héros non débloqués sont grisés avec leur défi et ne peuvent pas être choisis
- [x] L'écran titre applique le même verrou (bouton « Choisir » désactivé avec le défi)
- [x] Thème `UiTheme`, or réservé aux récompenses, textes dans `fr.po` (lint des chaînes vert)
- [ ] Fanfare brève au déblocage (Visual/Audio Requirements) — non faite, voir notes

---

## Files

- src/ui/meta_ui_model.gd, src/ui/meta_end_panel.gd, src/ui/meta_hub_section.gd (nouveaux)
- src/ui/hud_end_screen.gd (`meta_panel`, `show_meta`), src/ui/hud.gd (1 ligne)
- src/levels/hub/hub.gd (ligne de rang, panneau Maîtrise, verrou du Vestiaire, héros autorisé)
- src/ui/main_menu.gd (verrou du choix de héros)
- src/core/profile_service.gd (`equip_title`), src/core/meta_model.gd (`with_hero_lock`, `allowed_hero`)
- assets/i18n/fr.po (clés `meta.*`)
- tests/unit/meta/meta_ui_model_test.gd, tests/integration/meta/meta_ui_test.gd
- tools/qa/capture_meta.gd

---

## Test Evidence

**Story Type**: UI
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — meta_ui_model_test.gd (6), meta_ui_test.gd (6) ; suite complète : 857 cas, 0 échec
**Captures** (xvfb, OpenGL, 1920×1080, `tools/qa/capture_meta.gd`) :
- production/qa/evidence/meta-end-screen-2026-11-12.png — victoire, « Débloqué : titre « Sans filet » », +80 PM, barre de rang
- production/qa/evidence/meta-hub-records-2026-11-12.png — ligne de rang et bouton « Objectifs et déblocages »
- production/qa/evidence/meta-hub-mastery-2026-11-12.png — panneau Maîtrise
- production/qa/evidence/meta-locker-2026-11-12.png — Vestiaire, clé à `true`
- production/qa/evidence/meta-locker-locked-2026-11-12.png — Vestiaire, clé à `false`, profil neuf

---

## Completion Notes (2026-11-12, session autonome)

- Le bloc complet ne tenait pas dans le Tableau des records (le bouton « Fermer » sortait de l'écran) : le tableau garde une ligne de rang et un bouton, le détail est dans un panneau voisin « Maîtrise ». La zone d'historique passe de 220 à 170 px pour compenser la ligne ajoutée.
- Le titre équipé n'est affiché que dans le panneau Maîtrise (pas sous le nom du héros en partie).
- Fanfare de déblocage non faite : aucun événement sonore dédié dans `audio.json`, à ajouter avec l'epic Sons.
- Le panneau Maîtrise est construit à l'ouverture du hub ; il reflète le profil au retour d'une partie.
- À valider en jeu par Juan David : lisibilité de l'écran de fin quand plusieurs objectifs et plusieurs déblocages tombent ensemble (bandeau sur deux lignes).
