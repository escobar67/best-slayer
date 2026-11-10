# Story 005: Points d'apparition en anneau et groupes (F6, R7, R9)

> **Epic**: Vagues & apparitions
> **Status**: Complete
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

- [x] CA-07 : avec 2 héros à 10 m l'un de l'autre, 500 positions tirées sont toutes à ≥ 8 m des deux héros, entre 9 et 22 m du héros choisi, sur un sol libre et dans l'arène
- [x] Un essai est rejeté s'il sort de l'arène ou s'approche à moins de 4 m d'une zone dangereuse (groupe `hazard`) ; sans essai valide, l'essai valable le plus éloigné des héros
- [x] Héros d'ancrage à tour de rôle, en partant d'un emplacement tiré dans `spawns`
- [x] R7 : les membres d'un groupe (1 à 4, même type) sont à moins de 3 m les uns des autres, et chacun respecte la distance minimale aux héros quand c'est possible
- [x] Dans l'arène réelle, les positions tirées ne sont jamais dans un obstacle (requête physique)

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
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-10) — tests/unit/waves/spawn_placer_ring_test.gd (6 tests), tests/integration/waves/wave_spawn_ring_test.gd (300 positions dans l'arène réelle) ; suite complète 288 tests, 0 échec

---

## Dependencies

- Depends on: —
- Unlocks: Story 006

---

## Completion Notes (2026-11-10, session autonome de Claude)

- `src/gameplay/waves/spawn_placer.gd` (nouveau) : `pick` (F6, jusqu'à `spawn_attempts` essais dans l'anneau 9–22 m, repli sur l'essai valable le plus éloigné), `is_valid` (R9 : arène, sol libre, ≥ 8 m de tout héros, ≥ 4 m de toute zone dangereuse), `group_member` (R7), `anchor_index` (tour de rôle). Sol libre = `Callable` injecté.
- `wave_manager.gd` : `_pick_spawn_position` délègue ; héros d'ancrage à tour de rôle à partir d'un emplacement tiré dans `spawns` au début de chaque vague ; `_is_free` (requête `intersect_point`, API déjà utilisée dans le projet ; rien de neuf dans `docs/engine-reference/godot/` à ce sujet) ; zones dangereuses lues dans le groupe `hazard` (même convention que `MatchServer.safe_point`) ; `_clamp_to_arena` supprimé.
- `arena_waves.json` : `spawn_hazard_distance` 4, `spawn_attempts` 25, `spawn_free_probe_height` 0,5, `group_radius` 1,4, `group_attempts` 6.
- **Écarts corrigés** : (1) les essais hors de l'arène étaient ramenés au bord (et sortaient alors de l'anneau) au lieu d'être rejetés ; (2) membres de groupe jusqu'à 2,5 m du centre (jusqu'à 5 m entre eux, R7 en demande < 3) et sans contrôle des 8 m ; (3) pas de zone dangereuse ; (4) le héros d'ancrage était tiré à chaque groupe au lieu du tour de rôle.
- **Bug trouvé par le test d'intégration (vu en échec avant correction)** : la sonde de sol libre était à 1 m de haut, donc la marche (`Step`, 0,8 m) de l'arène était considérée libre et des ennemis pouvaient apparaître dans son collisionneur. Sonde abaissée à 0,5 m.
- « Hors de la vue » : le GDD ne demande pas d'apparitions hors caméra ; il impose l'anneau (≥ 8 m) et le cercle d'annonce, appliqués ici.
- Limite : un membre de groupe sans essai valable reprend la position du centre (deux ennemis superposés, séparés par la physique). Pas de « téléportation au point valide le plus proche » (cas limite du GDD pour l'arène procédurale, pas encore utile).
