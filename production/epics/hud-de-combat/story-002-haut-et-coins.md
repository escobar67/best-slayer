# Story 002: Haut de l'écran et coins : vague, temps, chrono, kills, série, vies, relances

> **Epic**: HUD de combat
> **Status**: Ready
> **Layer**: Presentation
> **Type**: UI
> **Estimate**: 2h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-11

## Context

**GDD**: `design/gdd/hud-de-combat.md` — Core Rules R1, R2 ; Edge Cases (boss + vague spéciale) ; CA-01, CA-02, CA-07
**Requirement**: `TR-hud-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0002 / ADR-0014
**ADR Decision Summary**: le HUD écoute les signaux (héros local, Vagues, Boss, MatchServer) et n'écrit jamais l'état ; interface construite en code, échelle par réglage joueur
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [ ] Haut centre : numéro de vague, type de vague spéciale, **temps restant** de la vague, chrono de partie (CA-01)
- [ ] Pendant un boss : la barre de boss **remplace** la zone de vague (CA-07)
- [ ] Haut gauche : kills et série de kills
- [ ] Bas droite : réapparitions restantes (♥ ×N) ; bas gauche : relances restantes et offres en attente
- [ ] Centre libre : aide des touches masquée après la préparation (CA-02)
- [ ] Capture retenue

---

## Implementation Notes

Le HUD lit l'état exposé (`phase`, `current_wave`, `elapsed`) et un accesseur en lecture seule du temps restant ; il ne décide rien.

---

## Files

- src/ui/combat_hud_model.gd, src/ui/hud.gd, src/ui/hud_extra.gd
- src/gameplay/waves/wave_manager.gd (ajout minimal : `wave_time_left()`)
- tests/unit/ui/combat_hud_model_test.gd

---

## Test Evidence

**Story Type**: UI
**Status**: [ ] À faire

---

## Dependencies

- Depends on: 001
- Unlocks: —
