# Story 006: Barre de boss (PV, marqueurs de phase, déséquilibre, Étourdi)

> **Epic**: Boss scriptés
> **Status**: Ready
> **Layer**: Presentation
> **Type**: UI
> **Estimate**: 2h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-10

## Context

**GDD**: `design/gdd/boss-scriptes.md` — UI Requirements, Visual/Audio (Étourdi) ; `design/gdd/hud-de-combat.md`
**Requirement**: `TR-boss-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0002 / ADR-0005
**ADR Decision Summary**: l'interface écoute les signaux du boss, jamais l'inverse ; retour visuel local
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [ ] Barre de vie en haut de l'écran avec nom et **marqueurs de phase** aux seuils
- [ ] Jauge de déséquilibre sous la barre ; elle s'illumine pendant l'Étourdi (signal `staggered`)
- [ ] Bannière d'entrée (nom + sous-titre), annonce de phase
- [ ] Capture d'écran retenue dans `production/qa/evidence/`

---

## Implementation Notes

Logique de placement des marqueurs testable sans scène (fractions → positions).

---

## Files

- src/ui/hud_extra.gd

---

## Test Evidence

**Story Type**: UI
**Status**: [ ] production/qa/evidence/boss-bar-*.png

---

## Dependencies

- Depends on: Story 002, 003
- Unlocks: —
