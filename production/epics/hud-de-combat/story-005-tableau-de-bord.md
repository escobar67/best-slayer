# Story 005: Tableau de bord (Tab maintenu) : objets par rareté, stats, graine

> **Epic**: HUD de combat
> **Status**: Ready
> **Layer**: Presentation
> **Type**: Integration
> **Estimate**: 2h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-11

## Context

**GDD**: `design/gdd/hud-de-combat.md` — Core Rules R4 ; Edge Cases (inventaire illimité) ; CA-06
**Requirement**: `TR-hud-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0002 / ADR-0014
**ADR Decision Summary**: le HUD écoute les signaux (héros local, Vagues, Boss, MatchServer) et n'écrit jamais l'état ; interface construite en code, échelle par réglage joueur
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [ ] Tab maintenu : objets regroupés **par rareté** (en-têtes), exemplaires, stats finales, graine de la partie (CA-06)
- [ ] En solo le jeu n'est pas en pause
- [ ] Défile quand la liste est longue
- [ ] Test d'intégration avec 12 objets
- [ ] Capture retenue

---

## Implementation Notes

La graine passe du coin de l'écran au tableau de bord (moins d'encombrement en combat).

---

## Files

- src/ui/hud_sheet.gd, src/ui/hud_model.gd
- tests/integration/ui/dashboard_test.gd

---

## Test Evidence

**Story Type**: Integration
**Status**: [ ] À faire

---

## Dependencies

- Depends on: —
- Unlocks: —
