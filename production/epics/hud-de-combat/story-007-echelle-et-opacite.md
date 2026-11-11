# Story 007: Taille (75 – 125 %) et opacité (50 – 100 %) du HUD

> **Epic**: HUD de combat
> **Status**: Ready
> **Layer**: Presentation
> **Type**: UI
> **Estimate**: 1h30
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-11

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

- [ ] Taille 75 – 125 % et opacité 50 – 100 %, lues dans les réglages joueur (`Settings.gameplay` : `hud_scale`, `hud_opacity`), bornées par `assets/data/hud.json`
- [ ] Les éléments restent ancrés à leurs coins à toutes les tailles, rien n'est coupé
- [ ] Mise à jour en direct au signal `gameplay_changed`
- [ ] Captures retenues à 75 % et 125 %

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
**Status**: [ ] À faire

---

## Dependencies

- Depends on: 001, 002
- Unlocks: Menus (curseurs dans les Options, équipe Menus)
