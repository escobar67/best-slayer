# Story 001: Disposition bas centre : vie, XP, niveau et icônes Dash / Compétence / Ultime

> **Epic**: HUD de combat
> **Status**: Complete
> **Layer**: Presentation
> **Type**: UI
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-11

## Context

**GDD**: `design/gdd/hud-de-combat.md` — Core Rules R1, R9 ; Formulas F1, F2 ; CA-01, CA-03, CA-04, CA-05
**Requirement**: `TR-hud-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0002 / ADR-0014
**ADR Decision Summary**: le HUD écoute les signaux (héros local, Vagues, Boss, MatchServer) et n'écrit jamais l'état ; interface construite en code, échelle par réglage joueur
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] Bas centre : barre de vie avec valeur, sous elle la barre d'XP et le niveau (CA-01)
- [x] À droite : icônes **Dash**, **Compétence**, **Ultime** rondes, recharge circulaire, touche affichée lue dans les liaisons (suit le remappage, CA-05)
- [x] F1 : vie verte > 60 %, jaune 30 – 60 %, rouge ≤ 30 % ; chiffres toujours affichés (jamais la couleur seule) (CA-03)
- [x] F2 : remplissage = 1 − restant / total ; lame en vol = icône pleine et barrée (CA-04)
- [x] Emplacement d'ultime piloté par le signal `ultimate_changed` (optionnel) : un héros sans ce signal n'affiche pas d'icône d'ultime
- [x] Capture retenue dans `production/qa/evidence/`

---

## Implementation Notes

Toute la logique d'affichage (bandes de couleur, état d'icône, libellé court de touche) dans `combat_hud_model.gd`, testable sans scène. Les nœuds de la scène de l'arène sont conservés et repositionnés en code (pas d'édition de `arena.tscn`).

---

## Files

- src/ui/combat_hud_model.gd (nouveau, pur), src/ui/hud_ability_icon.gd (nouveau), src/ui/hud.gd, src/ui/hud_extra.gd
- src/gameplay/player/player.gd (ajout minimal : `is_skill_in_flight()`)
- assets/data/hud.json (nouveau) + data_manifest.json
- tests/unit/ui/combat_hud_model_test.gd ; tools/qa/capture_hud.gd

---

## Test Evidence

**Story Type**: UI
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-11) — tests/unit/ui/combat_hud_model_test.gd (suite complète : 431 tests, 0 échec) ; capture retenue production/qa/evidence/hud-layout-2026-11-11.png

---

## Dependencies

- Depends on: —
- Unlocks: 002, 003, 007

---

## Completion Notes (2026-11-11, session autonome de Claude)

- `src/ui/combat_hud_model.gd` (pur) : bandes de vie F1 (vert > 60 %, jaune 30 – 60 %, rouge ≤ 30 %, rouge = `#E0331F` de l'art bible), état d'icône F2 (lame en vol = pleine et barrée), jauge d'ultime, front montant « prête », libellé court des touches. Textes via `TranslationServer.translate` (msgid français, prêt pour ADR-0014).
- `src/ui/hud_ability_icon.gd` : icône ronde dessinée en code (silhouettes : double chevron pour le dash, V de la lame, étoile pour l'ultime), anneau de recharge, secteur assombri, barre diagonale en vol, liseré orange animé quand l'ultime est prêt, touche affichée dessous.
- `src/ui/hud.gd` : les nœuds de l'arène sont regroupés sous `HudRoot` et repositionnés en code (pas d'édition de `arena.tscn`) — vie + valeur en bas au centre, XP dessous, niveau sous l'XP, icônes à droite. Les anciennes barres Dash/Lame et la liste d'objets en texte sont masquées (pas supprimées). Les touches viennent de `Settings.binding_label` et se mettent à jour à `bindings_changed`. L'emplacement d'ultime n'apparaît que si le héros a le signal `ultimate_changed` ; d'autres capacités s'ajoutent dans `ABILITY_SLOTS` (méthode de ratio ou signal (valeur, max)).
- `hud_extra.gd` : ancienne jauge d'ultime retirée (remplacée par l'icône).
- `player.gd` : seul ajout, l'accesseur en lecture seule `is_skill_in_flight()`.
- `assets/data/hud.json` (nouveau domaine, déclaré dans `data_manifest.json`) : seuils, durées, bornes taille/opacité, mode des barres ennemies.
- Capture : `production/qa/evidence/hud-layout-2026-11-11.png` (1920×1080, vie 45 % en jaune, lame en vol barrée, ultime à 60 %). Reproduire : `xvfb-run -a -s "-screen 0 1920x1080x24" $G --path . --rendering-driver opengl3 --resolution 1920x1080 -s res://tools/qa/capture_hud.gd -- layout`.
- Écarts : touches clavier seulement (pas de libellé manette quand on joue à la manette) ; la graine et l'aide des touches chevauchaient encore l'ultime et les kills sur la capture — traité en story 002.
