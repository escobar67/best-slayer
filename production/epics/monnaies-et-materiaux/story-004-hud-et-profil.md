# Story 004: Compteurs du HUD, détail dans la fiche Tab, « Or gagné » au profil

> **Epic**: Monnaies & matériaux
> **Status**: Complete
> **Layer**: Presentation
> **Type**: UI
> **Estimate**: 2h
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/monnaies-et-materiaux.md` — règle 6, règle 8 ; UI Requirements ; Game Feel ; cas limite « ramassage au plafond »
**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] Barre compacte en haut à droite : Or, Ferrite, Os toujours visibles ; Cendre, Sève et Poussière dès qu'elles sont détenues (seconde ligne, sans recouvrir le bandeau de vague)
- [x] Fiche Tab : section « RESSOURCES » avec solde / plafond et usage de chaque ressource
- [x] Gain d'un matériau rare (Os, Poussière) : le compteur pulse à la couleur de la ressource, sans couper le rythme
- [x] Gain au plafond : message discret « Plafond atteint : +N XP »
- [x] Règle 6 : « Or gagné » de la partie (dotation de départ exclue) est ajouté à `stats.gold_earned` du profil en fin de partie
- [x] Textes d'interface via `tr()` et `assets/i18n/fr.po` ; thème `UiTheme` réutilisé
- [x] Captures : `production/qa/evidence/monnaies-butin-au-sol-2026-11-12.png` (compteurs), `monnaies-fiche-tab-2026-11-12.png`

---

## Implementation Notes

`wallet_model.gd` (pur) et `wallet_bar.gd` remplacent la boucle des trois icônes de `forge_shop.gd`. `hud.gd` n'est pas modifié. Écarts assumés : pas de hit-stop au gain rare (le GDD demande « aucune coupure du rythme », la pulsation suffit) ; l'info-bulle d'usage est posée sur chaque icône mais le HUD ignore la souris en combat, l'usage se lit donc dans la fiche Tab ; « Or gagné » est enregistré au profil mais pas encore affiché dans le menu des records.

---

## Files

- src/ui/wallet_model.gd, src/ui/wallet_bar.gd, src/ui/forge_shop.gd, src/ui/hud_sheet.gd
- src/core/profile_service.gd, src/gameplay/match/match_server.gd, assets/i18n/fr.po
- tests/unit/ui/wallet_model_test.gd, tests/integration/economy/wallet_hud_test.gd

---

## Test Evidence

**Story Type**: UI
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — wallet_model_test.gd (4), wallet_hud_test.gd (5) ; captures retenues et regardées

---

## Dependencies

- Depends on: 002, 003
- Unlocks: —
