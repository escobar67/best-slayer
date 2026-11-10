# Story 005: Points d'apparition en anneau et groupes (F6, R7, R9)

> **Epic**: Vagues & apparitions
> **Status**: Ready
> **Layer**: Feature
> **Type**: Integration
> **Estimate**: 4h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-10

## Context

**GDD**: `design/gdd/vagues-et-apparitions.md`
**Requirement**: `TR-vagues-002`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0007 / ADR-0012
**ADR Decision Summary**: positions, ancres et tailles de groupe tirées dans `spawns` ; sol libre par requête physique
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: MEDIUM

---

## Acceptance Criteria

- [ ] CA-07 : avec 2 héros à 10 m l'un de l'autre, 500 positions tirées sont toutes à ≥ 8 m des deux héros, entre 9 et 22 m du héros choisi, sur un sol libre et dans l'arène
- [ ] Un essai est rejeté s'il sort de l'arène ou s'approche à moins de 4 m d'une zone dangereuse (groupe `hazard`) ; sans essai valide, l'essai valable le plus éloigné des héros
- [ ] Héros d'ancrage à tour de rôle, en partant d'un emplacement tiré dans `spawns`
- [ ] R7 : les membres d'un groupe (1 à 4, même type) sont à moins de 3 m les uns des autres, et chacun respecte la distance minimale aux héros quand c'est possible
- [ ] Dans l'arène réelle, les positions tirées ne sont jamais dans un obstacle (requête physique)

---

## Implementation Notes

`src/gameplay/waves/spawn_placer.gd` : fonctions pures avec un `Callable` « sol libre » injecté (requête `intersect_point` dans le jeu, faux sol dans les tests unitaires).

---

## Files

- src/gameplay/waves/spawn_placer.gd
- src/gameplay/waves/wave_manager.gd
- assets/data/arena_waves.json
- tests/unit/waves/spawn_placer_ring_test.gd
- tests/integration/waves/wave_spawn_ring_test.gd

---

## Test Evidence

**Story Type**: Integration
**Status**: [ ] Tests à écrire

---

## Dependencies

- Depends on: —
- Unlocks: Story 006
