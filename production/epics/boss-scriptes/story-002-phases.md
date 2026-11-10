# Story 002: Phases par seuils de PV

> **Epic**: Boss scriptés
> **Status**: Ready
> **Layer**: Feature
> **Type**: Logic
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-10

## Context

**GDD**: `design/gdd/boss-scriptes.md` — R5, cas limites « gros coup » et « seuil pendant l'Étourdi » ; CA-05
**Requirement**: `TR-boss-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0003 / ADR-0006
**ADR Decision Summary**: `BossBase extends EnemyBase` + phases ; durées en ticks
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [ ] Seuils par boss dans les données (50 % ; 66 / 33 % pour le final)
- [ ] Un coup qui ferait sauter un seuil s'arrête au seuil, le reste est perdu (CA-05 : 51 % → 50 %, pas 30 %)
- [ ] Au changement : 1,5 s d'invulnérabilité, onde qui repousse les héros **sans dégâts**, nouvelle liste d'attaques
- [ ] Seuil atteint pendant l'Étourdi : l'Étourdi se termine d'abord, puis le changement de phase
- [ ] Signal `phase_changed(phase)`

---

## Implementation Notes

Objet pur `BossPhases` (seuils, plafond des dégâts, changement différé). Recul de l'onde : déplacement des héros
dans un rayon pendant quelques ticks (comme l'aspiration du Grand Recycleur), sans paquet de dégâts.

---

## Files

- src/gameplay/bosses/boss_phases.gd (nouveau), boss_base.gd
- assets/data/bosses.json (`phase_change`)

---

## Test Evidence

**Story Type**: Logic
**Status**: [ ] tests/unit/bosses/boss_phase_test.gd

---

## Dependencies

- Depends on: Story 001
- Unlocks: Story 005
