# Story 002: Brancher XpMath et les bonus de niveau dans le héros

> **Epic**: XP & niveaux
> **Status**: Ready
> **Layer**: Core
> **Type**: Integration
> **Estimate**: 4h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-08

## Context

**GDD**: `design/gdd/xp-et-niveaux.md`
**Requirement**: `TR-xp-002`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0002 / ADR-0006
**ADR Decision Summary**: signaux typés ; simulation 60 Hz avec serveur autoritaire
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: MEDIUM

---

## Acceptance Criteria

- [ ] player.gd utilise XpMath.add_xp et émet leveled_up une fois par niveau
- [ ] Les bonus de niveau passent par StatBlock (source `level`)
- [ ] Le gameplay reste testé en jeu avant validation

---

## Implementation Notes

Modifie le gameplay (courbe de niveaux). À faire seulement après décision du joueur.

---

## Files

- src/gameplay/player/player.gd

---

## Test Evidence

**Story Type**: Integration
**Status**: [ ] Not yet created

---

## Dependencies

- Depends on: Story 001, Stats 004
- Unlocks: —
