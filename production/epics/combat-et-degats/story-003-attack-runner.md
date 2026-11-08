# Story 003: AttackRunner : phases, zone balayée, une touche par cible

> **Epic**: Combat & dégâts
> **Status**: Ready
> **Layer**: Core
> **Type**: Integration
> **Estimate**: L
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-08

## Context

**GDD**: `design/gdd/combat-et-degats.md`
**Requirement**: `TR-combat-003`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0004: Détection des coups : zones actives balayées par la physique
**ADR Decision Summary**: Détection par requêtes de forme sur calques dédiés pendant la phase active, registre « déjà touché » par attaque ; dégâts résolus par `Combat.apply(DamagePacket, Hurtbox)`.
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: HIGH

---

## Acceptance Criteria

- [ ] Les attaques jouent préparation / active / récupération en ticks (CA-04)
- [ ] Zone balayée sur 140° et 2,8 m, une seule touche par cible et par coup (CA-05)

---

## Implementation Notes

Requêtes de forme physiques pendant la phase active ; `HitRegistry` par attaque. Vérifier le comportement sous Jolt 4.7 (ADR-0004).

---

## Files

- `src/gameplay/combat/attack_runner.gd`
- `src/gameplay/combat/hit_registry.gd`
- `tests/integration/combat/`

---

## Test Evidence

**Story Type**: Integration
**Status**: [ ] Not yet created

---

## Dependencies

- Depends on: story-002-damage-packet-et-apply.md
- Unlocks: stories 004, 005
