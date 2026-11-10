# Story 004: Tirage des boss, entrée en scène, coop et rage

> **Epic**: Boss scriptés
> **Status**: Ready
> **Layer**: Feature
> **Type**: Logic
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-10

## Context

**GDD**: `design/gdd/boss-scriptes.md` — R1, R2 (+ cas limite « héros tous morts »), R8, R10, F4 ; CA-01, CA-11, CA-12
**Requirement**: `TR-boss-003`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0007 / ADR-0011
**ADR Decision Summary**: flux `boss` ; MatchServer propriétaire de l'horloge et de la rage
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [ ] Boss de 10:00 et 20:00 tirés dans le flux `boss`, jamais le même deux fois ; chacun ≈ 50 % ± 3 % à 10:00 sur 1 000 graines (CA-01)
- [ ] Entrée : 2 s invulnérable sans attaquer ; retardée tant qu'aucun héros n'est vivant
- [ ] Rage : à 32:00 un coup de 30 fait 36 ; plafond × 2 (CA-11)
- [ ] Coop N = 2 : boss de 10:00 à 8 750 PV et seuil de déséquilibre 150 (CA-12)

---

## Implementation Notes

`BossRules.pick_mid_boss` (pur) remplace le tirage inline du directeur de vagues (changement minimal dans
`wave_manager.gd`). Coop appliquée par `BossBase` à l'apparition (nombre de héros du groupe `player`).

---

## Files

- src/gameplay/bosses/boss_rules.gd, boss_base.gd
- src/gameplay/waves/wave_manager.gd (appel de `pick_mid_boss`, hors périmètre — minimal)
- assets/data/bosses.json (`coop`)

---

## Test Evidence

**Story Type**: Logic
**Status**: [ ] tests/unit/bosses/boss_schedule_test.gd

---

## Dependencies

- Depends on: Story 001
- Unlocks: Story 005
