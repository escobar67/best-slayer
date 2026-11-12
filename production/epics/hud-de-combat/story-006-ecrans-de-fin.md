# Story 006: Écrans de fin : Victoire / Défaite avec bilan, Rejouer et Hub

> **Epic**: HUD de combat
> **Status**: [x] Tests passés + capture retenue (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — tests/integration/ui/end_screen_test.gd, tests/unit/ui/combat_hud_model_test.gd ; production/qa/evidence/hud-end-2026-11-12.png
> **Layer**: Presentation
> **Type**: Integration
> **Estimate**: 2h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/hud-de-combat.md` — Core Rules R7 ; CA-08
**Requirement**: `TR-hud-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0002 / ADR-0014
**ADR Decision Summary**: le HUD écoute les signaux (héros local, Vagues, Boss, MatchServer) et n'écrit jamais l'état ; interface construite en code, échelle par réglage joueur
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] Victoire / Défaite : temps, kills, niveau, vague atteinte, cause (ex. « Temps écoulé ») (CA-08)
- [x] Boutons **Rejouer** (Entrée) et **Hub** ; navigation clavier / manette, focus sur Rejouer
- [x] Panneau semi-transparent, lisible, construit en code
- [x] Test d'intégration : défaite par temps écoulé
- [x] Capture retenue

---

## Implementation Notes

Le texte du bilan est produit par le modèle pur (`end_summary`). Le HUD ne relance rien lui-même hors des deux boutons.

---

## Files

- src/ui/hud_end_screen.gd (nouveau), src/ui/hud.gd, src/ui/combat_hud_model.gd
- tests/integration/ui/end_screen_test.gd

---

## Test Evidence

**Story Type**: Integration
**Status**: [x] Tests passés + capture retenue (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — tests/integration/ui/end_screen_test.gd, tests/unit/ui/combat_hud_model_test.gd ; production/qa/evidence/hud-end-2026-11-12.png

---

## Dependencies

- Depends on: —
- Unlocks: —

---

## Completion Notes

- Nouveau `src/ui/hud_end_screen.gd` : panneau semi-transparent construit en code par-dessus l'illustration de fin
  (`bg_victoire` / `bg_defaite`, déjà en place), titre, cause en rouge (défaite) ou titre doré (victoire), bilan du
  modèle pur, boutons « Rejouer (Entrée) » — focus par défaut — et « Hub (Échap) », voisins de focus pour la manette.
- `combat_hud_model.end_summary()` : ajoute la ligne « Dégâts infligés » (cumul `MatchServer.damage_dealt`, story
  profil-002) et reconnaît les raisons réelles du serveur (`abandoned`, `no_lives`, `boss_missing`).
- `hud.gd` (modification ciblée) : `_on_victory` / `_on_defeat` affichent l'écran au lieu de la bannière « K.O. » ;
  `_replay()` / `_go_hub()` partagés par les boutons et les touches.
- Tests : `tests/integration/ui/end_screen_test.gd` (défaite par temps écoulé : cause, temps, kills, niveau, vague,
  dégâts, focus sur Rejouer, branchements ; victoire sans cause), 3 tests de `end_summary` dans `combat_hud_model_test.gd`.
- Capture : `production/qa/evidence/hud-end-2026-11-12.png` (`tools/qa/capture_hud.gd -- end`).
- À voir en jeu : finir une partie (ou se laisser tuer 3 fois) puis Entrée → nouvelle partie, Échap → hub.

### Ajout du 2026-11-12 (Claude, branche `claude/2026-11-12-ecrans-de-fin`, après intégration du dev quotidien)
Deux versions de cette story ont été faites en parallèle ; celle de `main` est gardée (bloc Maîtrise, dégâts), avec ces corrections :
- **Raccourcis du HUD retirés** : `hud.gd` relançait la partie sur Entrée et ramenait au hub sur Échap dès la fin, par-dessus
  l'écran de fin. Un saut au moment de la victoire relançait donc la partie sans montrer le bilan.
- **Verrou des boutons** (`hud.json` > `end_screen_lock` 0,8 s, `end_screen_lock_quiet` 0,35 s, `end_screen_lock_max` 2,5 s) :
  fondu d'apparition, puis boutons actifs quand le joueur a cessé d'appuyer ; une seule demande par écran. `data_version` 2 → 3.
- **Une seule fin par partie** : une défaite signalée après la victoire ne crée plus un second écran ni une seconde illustration.
- **Plus d'offre d'amélioration après la fin** (`levelup_ui.gd`) : elle mettait le jeu en pause par-dessus le bilan.
- **Focus lisible** : liseré clair sur le bouton qui a le focus, distinct du survol de la souris.
Preuves : 7 tests ajoutés à `end_screen_test.gd` (profil de test isolé), 3 au modèle ; suite complète 982 / 982 ;
capture `production/qa/evidence/hud-end-2026-11-12.png` (verrou levé, focus sur Rejouer).
