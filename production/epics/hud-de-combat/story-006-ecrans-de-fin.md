# Story 006: Écrans de fin : Victoire / Défaite avec bilan, Rejouer et Hub

> **Epic**: HUD de combat
> **Status**: Complete — tests passés + captures retenues (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12)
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

Décisions prises en session autonome (2026-11-12, à valider par Juan David) :

- **Verrou des boutons** (ajout, reporté dans le GDD R7 et ses réglages) : saut et « valider » partagent la même touche
  (Espace, bouton A). Avant, un saut au moment de la victoire relançait la partie sans qu'on voie le bilan. Les boutons
  ne répondent qu'après `end_screen_lock` (0,8 s, le temps du fondu), puis quand le joueur a cessé d'appuyer pendant
  `end_screen_lock_quiet` (0,35 s), au plus tard après `end_screen_lock_max` (2,5 s). Valeurs dans `assets/data/hud.json`.
- **Libellé « Retour au hub »** au lieu de « Hub » (plus clair ; Échap reste le raccourci).
- **Mise en page** : le contenu se cale à gauche à la victoire et au centre à la défaite, pour ne pas recouvrir le héros
  de l'illustration (`design/art/PNG/fond_victoire.png`, `fond_defaite.png`). Titre « VICTOIRE » en or (couleur des récompenses).
- **Focus** : liseré clair propre à ces deux boutons, distinct du survol de la souris (le thème donne le même cadre aux deux).
- **Plus d'offre d'amélioration après la fin** (`levelup_ui.gd`) : de l'XP ramassée après la victoire ouvrait une offre
  par-dessus l'écran de fin, mettait le jeu en pause et reprenait la souris.
- **Motifs du serveur** : « abandoned » affiche maintenant « Partie abandonnée » (le modèle attendait « abandon ») ;
  « boss_missing » affiche « Boss final introuvable ».
- `data_version` 2 → 3 (nouvelles clés dans `hud.json`).

Écarts connus : ADR-0014 est encore *Proposed* ; les tailles de police sont en pixels (pas de `UiScale`), comme le reste de
l'interface. L'aide « Entrée / Échap » ne change pas à la manette (A / B). Aucun son d'interface (pas d'événement audio prévu).

---

## Files

- src/ui/hud_end_screen.gd (nouveau), src/ui/hud.gd, src/ui/combat_hud_model.gd, src/ui/levelup_ui.gd (garde de fin de partie)
- assets/data/hud.json, assets/data/data_manifest.json
- tests/integration/ui/end_screen_test.gd (nouveau), tests/unit/ui/combat_hud_model_test.gd,
  tests/integration/wave_transition_test.gd (le titre de victoire se lit sur l'écran de fin), tests/integration/match_server_test.gd (`data_version`)
- tools/qa/capture_hud.gd (scénarios `end_victory`, `end_defeat`)
- design/gdd/hud-de-combat.md (R7, réglages)

---

## Test Evidence

**Story Type**: Integration
**Status**: [x] Tests passés — `tests/integration/ui/end_screen_test.gd` (10 tests : défaite par temps écoulé avec bilan complet,
Entrée relance, verrou, appuis répétés, navigation droite + valider, focus perdu, Échap, victoire, pas d'offre après la fin,
une seule fin), `tests/unit/ui/combat_hud_model_test.gd` (bilan, motifs du serveur, verrou, fondu) ; captures
`production/qa/evidence/hud-end-victory-2026-11-12.png`, `hud-end-defeat-time-2026-11-12.png`, et en 16:10
`hud-end-victory-16x10-2026-11-12.png`, `hud-end-defeat-time-16x10-2026-11-12.png` (`tools/qa/capture_hud.gd`)

---

## Dependencies

- Depends on: —
- Unlocks: —

## Completion Notes
**Completed**: 2026-11-12
**Criteria**: 5/5 passing
**Deviations**: ADR-0014 encore Proposed (advisory) ; fichiers hors de la liste d'origine ajoutés à « Files » (données, garde de `levelup_ui.gd`, tests liés, outil de capture, GDD)
**Test Evidence**: tests/integration/ui/end_screen_test.gd ; production/qa/evidence/hud-end-*-2026-11-12.png
**Run result**: OBSERVED — captures 1280×720 et 1152×720 ouvertes et comparées à `design/art/PNG/` ; enchaînement réel vérifié sous affichage virtuel (fin → Entrée recharge l'arène et reprend la souris ; fin → Échap ouvre le hub)
**Reviewed by**: relecture indépendante par un agent (code, accessibilité, tests) — approuvé avec réserves, réserves corrigées sauf l'aide de touches à la manette
