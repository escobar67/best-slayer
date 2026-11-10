# Story 006: Déroulé de vague : annonces, fin de vague, boss, déterminisme (R8, R10, R11, R14)

> **Epic**: Vagues & apparitions
> **Status**: Ready
> **Layer**: Feature
> **Type**: Integration
> **Estimate**: 5h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-10

## Context

**GDD**: `design/gdd/vagues-et-apparitions.md`
**Requirement**: `TR-vagues-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0011 / ADR-0006 / ADR-0007
**ADR Decision Summary**: MatchServer seul propriétaire de l'état ; délais en ticks à 60 Hz
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: MEDIUM

---

## Acceptance Criteria

- [ ] CA-08 : chaque ennemi apparaît exactement `marker_ticks` (36) ticks après son cercle, à la même position ; aucun ennemi sans cercle
- [ ] CA-09 : une vague terminée par le temps annule sa file ; les survivants restent et comptent dans le plafond de la vague suivante
- [ ] Fin de vague au nettoyage : seuls les ennemis de la vague en cours comptent (les survivants d'une vague précédente ne la bloquent pas)
- [ ] CA-10 : à l'heure du boss, la file et les cercles en cours sont annulés, plus aucune apparition jusqu'à sa mort, puis pause et vague suivante (marquée « après boss »)
- [ ] CA-13 : même graine → mêmes compositions, types de vague, Élites, affixes et positions sur 10 vagues ; aucun appel de hasard global dans `src/gameplay/waves/`
- [ ] Aucun héros vivant : les apparitions sont suspendues, l'horloge de la vague continue

---

## Implementation Notes

Annonces en ticks dans `_physics_process` (plus de `Tween` pour la logique : le cercle n'est plus que l'image), suivi des ennemis par vague, signaux `spawn_announced` et `enemy_spawned`.

---

## Files

- src/gameplay/waves/wave_manager.gd
- tests/integration/waves/wave_flow_test.gd
- tests/unit/waves/wave_determinism_test.gd

---

## Test Evidence

**Story Type**: Integration
**Status**: [ ] Tests à écrire

---

## Dependencies

- Depends on: Stories 001 à 005
- Unlocks: —
