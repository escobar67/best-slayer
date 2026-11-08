# Story 002: DamagePacket, Hurtbox et Combat.apply

> **Epic**: Combat & dégâts
> **Status**: Ready
> **Layer**: Core
> **Type**: Integration
> **Estimate**: L
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-08

## Context

**GDD**: `design/gdd/combat-et-degats.md`
**Requirement**: `TR-combat-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0004: Détection des coups : zones actives balayées par la physique
**ADR Decision Summary**: Détection par requêtes de forme sur calques dédiés pendant la phase active, registre « déjà touché » par attaque ; dégâts résolus par `Combat.apply(DamagePacket, Hurtbox)`.
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: HIGH

---

## Acceptance Criteria

- [ ] `DamagePacket` fige la stat de dégâts au début de l'attaque
- [ ] Chaque combattant a une `Hurtbox` ; `Combat.apply(packet, target)` applique `combat_math`
- [ ] Le serveur seul applique les dégâts (CA-11)

---

## Implementation Notes

À faire par étapes : d'abord le paquet et l'autoload `Combat` en parallèle du code actuel (`take_hit`), puis migrer héros et ennemis un à un avec test de jeu entre chaque.

---

## Files

- `src/gameplay/combat/damage_packet.gd`
- `src/gameplay/combat/hurtbox.gd`
- `src/gameplay/combat/combat.gd`
- `tests/integration/combat/`

---

## Test Evidence

**Story Type**: Integration
**Status**: [ ] Not yet created

---

## Dependencies

- Depends on: story-001-calculs-purs.md
- Unlocks: stories 003 à 005
