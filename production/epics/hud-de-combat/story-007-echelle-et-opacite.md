# Story 007: Taille (75 – 125 %) et opacité (50 – 100 %) du HUD

> **Epic**: HUD de combat
> **Status**: [x] Tests passés + captures retenues (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — tests/unit/ui/hud_scaler_test.gd, tests/integration/ui/hud_scale_test.gd ; production/qa/evidence/hud-scale75-2026-11-12.png, hud-scale125-2026-11-12.png
> **Layer**: Presentation
> **Type**: UI
> **Estimate**: 1h30
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/hud-de-combat.md` — Core Rules R8 ; Edge Cases (16:10 / 21:9) ; Tuning Knobs
**Requirement**: `TR-hud-002`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0002 / ADR-0014
**ADR Decision Summary**: le HUD écoute les signaux (héros local, Vagues, Boss, MatchServer) et n'écrit jamais l'état ; interface construite en code, échelle par réglage joueur
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] Taille 75 – 125 % et opacité 50 – 100 %, lues dans les réglages joueur (`Settings.gameplay` : `hud_scale`, `hud_opacity`), bornées par `assets/data/hud.json`
- [x] Les éléments restent ancrés à leurs coins à toutes les tailles, rien n'est coupé
- [x] Mise à jour en direct au signal `gameplay_changed`
- [x] Captures retenues à 75 % et 125 %

---

## Implementation Notes

Les contrôles du HUD sont regroupés sous une racine plein écran dont la taille vaut viewport / échelle et le `scale` vaut l'échelle : les ancrages restent aux coins. ADR-0014 est encore *Proposed* : écart signalé.

---

## Files

- src/ui/hud.gd, src/ui/combat_hud_model.gd, src/core/settings_model.gd (2 clés par défaut)
- tests/unit/ui/combat_hud_model_test.gd

---

## Test Evidence

**Story Type**: UI
**Status**: [x] Tests passés + captures retenues (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — tests/unit/ui/hud_scaler_test.gd, tests/integration/ui/hud_scale_test.gd ; production/qa/evidence/hud-scale75-2026-11-12.png, hud-scale125-2026-11-12.png

---

## Dependencies

- Depends on: 001, 002
- Unlocks: Menus (curseurs dans les Options, équipe Menus)

---

## Completion Notes

- Nouveau `src/ui/hud_scaler.gd` (fonctions pures testées + `apply`) : chaque élément du HUD est mis à l'échelle autour
  de son **point d'ancrage à l'écran** (pivot = ancre − position) ; la racine `HudRoot` suit `combat_hud_model.scaled_root`
  (taille = écran / échelle). Les calques plein écran (illustration de fin, panneau de la forge), l'écran de fin et les
  bannières d'annonce sont exclus (`hud_fixed`).
- Réglages joueur `Settings.gameplay.hud_scale` / `hud_opacity` (défauts 1,0 dans `settings_model.gd`), bornés par
  `assets/data/hud.json` (0,75 – 1,25 ; 0,5 – 1,0) ; curseurs « Taille du HUD » / « Opacité du HUD » dans Options → Jeu
  (textes via `tr()`, clés dans `assets/i18n/fr.po`).
- `hud.gd` (ciblé) : `apply_hud_settings()` au démarrage, au signal `gameplay_changed` (mise à jour en direct) et au
  redimensionnement de la fenêtre ; les compteurs de la forge (coin haut droit) suivent la taille ; opacité pleine en fin
  de partie ; la lueur d'XP garde l'opacité choisie.
- Tests : `tests/unit/ui/hud_scaler_test.gd` (4), `tests/integration/ui/hud_scale_test.gd` (4 : tout reste dans l'écran
  à 75 % et 125 %, opacité, bornes).
- Captures : `production/qa/evidence/hud-scale75-2026-11-12.png`, `hud-scale125-2026-11-12.png`
  (`tools/qa/capture_hud.gd -- scale75|scale125|opacity50`).
- Écarts : ADR-0014 est encore *Proposed* ; les résolutions 16:10 / 21:9 ne sont couvertes que par construction
  (ancrages) — à vérifier en jeu en redimensionnant la fenêtre.
