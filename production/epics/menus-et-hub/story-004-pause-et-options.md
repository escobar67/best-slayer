# Story 004: Menu pause conforme et options enregistrées à la fermeture

> **Epic**: Menus & interface du hub
> **Status**: [x] Tests passés + capture retenue (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — tests/integration/menus/pause_menu_test.gd, rebind_swap_test.gd ; production/qa/evidence/pause-mid-wave-2026-11-12.png
> **Layer**: Presentation
> **Type**: Integration + UI
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/menus-et-hub.md` (Core Rules 7, 8, 9) ; `profil-et-sauvegarde.md` (R4, R10)
**Requirement**: `TR-menus-001`

**ADR Governing Implementation**: ADR-0010 (remappage), ADR-0009 (`settings.cfg`)
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: MEDIUM (ADR-0010)

---

## Acceptance Criteria

- [x] CA-06 — Solo en pleine vague : ouvrir la pause fige le jeu, « Suspendre » est grisé avec « Disponible à la fin de
      la vague » (texte du GDD ; le prototype dit « possible à la fin de la vague »), « Abandonner » demande confirmation.
- [x] CA-07 — Dash sur Maj, saut sur Espace : remapper dash sur Espace propose l'échange ; accepté, saut passe sur Maj ;
      gardé après rechargement de `settings.cfg` (dossier de test injecté).
- [x] Options : écrites une fois à la fermeture du panneau, pas à chaque mouvement de curseur.
- [x] Capture retenue `production/qa/evidence/pause-mid-wave-2026-11-12.png`.

---

## Files

- src/ui/pause_menu.gd, src/ui/options_menu.gd
- tests/integration/menus/pause_menu_test.gd, rebind_swap_test.gd (nouveaux)

---

## Test Evidence

**Story Type**: Integration + UI
**Status**: [x] Tests passés + capture retenue (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — tests/integration/menus/pause_menu_test.gd, rebind_swap_test.gd ; production/qa/evidence/pause-mid-wave-2026-11-12.png

---

## Dependencies

- Depends on: profil-et-sauvegarde story-003, story-004

---

## Completion Notes

- CA-06 vérifié et testé : la pause fige le jeu (horloge serveur arrêtée), « Suspendre — Disponible à la fin de la vague »
  grisé en vague, actif en pause entre vagues. **Écart corrigé** : « Retour au hub (abandonne) » abandonnait sans
  confirmation → passe désormais par `ConfirmDialog`.
- CA-07 : le remappage **échangeait d'office** en cas de conflit. `options_menu.request_rebind()` **propose** maintenant
  l'échange (« « Espace » est déjà utilisé par « Saut ». Échanger … ? » — Échanger / Annuler) ; accepté, les touches
  s'échangent ; refusé, rien ne change. Le réglage survit au rechargement de `settings.cfg` (dossier de test injecté).
- Options écrites une seule fois à la fermeture du panneau (fait dans profil-et-sauvegarde-004, vérifié ici avec le
  remappage).
- Tests : `tests/integration/menus/pause_menu_test.gd` (4), `tests/integration/menus/rebind_swap_test.gd` (3).
- Capture : `production/qa/evidence/pause-mid-wave-2026-11-12.png` (`tools/qa/capture_hud.gd -- pause`).
- À valider en jeu par Juan David : Échap → Options → Commandes → cliquer « Dash » puis appuyer sur Espace.
