# Story 005: Tableau de bord (Tab maintenu) : objets par rareté, stats, graine

> **Epic**: HUD de combat
> **Status**: Complete — tests passés + capture retenue (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-11)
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

- [x] Tab maintenu : objets regroupés **par rareté** (en-têtes), exemplaires, stats finales, graine de la partie (CA-06)
- [x] En solo le jeu n'est pas en pause
- [x] Défile quand la liste est longue
- [x] Test d'intégration avec 12 objets
- [x] Capture retenue

---

## Implementation Notes

La graine passe du coin de l'écran au tableau de bord (moins d'encombrement en combat) : ligne fixe sous les deux colonnes, hors défilement.
Le tableau est dessiné avec `z_index = 50` pour passer au-dessus des éléments du HUD (ils transparaissaient à travers la plaque).

---

## Files

- src/ui/hud_sheet.gd, src/ui/hud_model.gd
- tests/integration/ui/dashboard_test.gd

---

## Test Evidence

**Story Type**: Integration
**Status**: [x] Tests passés — `tests/integration/ui/dashboard_test.gd` (12 objets, Tab, graine, pas de pause), `tests/unit/ui/hud_sections_test.gd` ; capture `production/qa/evidence/hud-dashboard-2026-11-11.png` (`tools/qa/capture_dashboard.gd`)

---

## Dependencies

- Depends on: —
- Unlocks: —
