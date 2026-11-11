# Story 004: Menu pause conforme et options enregistrées à la fermeture

> **Epic**: Menus & interface du hub
> **Status**: In Review — texte de pause du GDD fait et testé ; reste à valider en jeu : échange de touches (CA-07) et écriture des options à la fermeture
> **Layer**: Presentation
> **Type**: Integration + UI
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-11

## Context

**GDD**: `design/gdd/menus-et-hub.md` (Core Rules 7, 8, 9) ; `profil-et-sauvegarde.md` (R4, R10)
**Requirement**: `TR-menus-001`

**ADR Governing Implementation**: ADR-0010 (remappage), ADR-0009 (`settings.cfg`)
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: MEDIUM (ADR-0010)

---

## Acceptance Criteria

- [ ] CA-06 — Solo en pleine vague : ouvrir la pause fige le jeu, « Suspendre » est grisé avec « Disponible à la fin de
      la vague » (texte du GDD ; le prototype dit « possible à la fin de la vague »), « Abandonner » demande confirmation.
- [ ] CA-07 — Dash sur Maj, saut sur Espace : remapper dash sur Espace propose l'échange ; accepté, saut passe sur Maj ;
      gardé après rechargement de `settings.cfg` (dossier de test injecté).
- [ ] Options : écrites une fois à la fermeture du panneau, pas à chaque mouvement de curseur.
- [ ] Capture retenue `production/qa/evidence/pause-mid-wave-2026-11-11.png`.

---

## Files

- src/ui/pause_menu.gd, src/ui/options_menu.gd
- tests/integration/menus/pause_menu_test.gd, rebind_swap_test.gd (nouveaux)

---

## Test Evidence

**Story Type**: Integration + UI
**Status**: [ ] Tests ; [ ] capture

---

## Dependencies

- Depends on: profil-et-sauvegarde story-003, story-004
