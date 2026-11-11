# Story 006: Écrans de fin : Victoire / Défaite avec bilan, Rejouer et Hub

> **Epic**: HUD de combat
> **Status**: Ready
> **Layer**: Presentation
> **Type**: Integration
> **Estimate**: 2h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-11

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

- [ ] Victoire / Défaite : temps, kills, niveau, vague atteinte, cause (ex. « Temps écoulé ») (CA-08)
- [ ] Boutons **Rejouer** (Entrée) et **Hub** ; navigation clavier / manette, focus sur Rejouer
- [ ] Panneau semi-transparent, lisible, construit en code
- [ ] Test d'intégration : défaite par temps écoulé
- [ ] Capture retenue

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
**Status**: [ ] À faire

---

## Dependencies

- Depends on: —
- Unlocks: —
