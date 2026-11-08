# Story 001: Calculs purs du combat (F1 à F9)

> **Epic**: Combat & dégâts
> **Status**: Complete
> **Layer**: Core
> **Type**: Logic
> **Estimate**: M
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-08

## Context

**GDD**: `design/gdd/combat-et-degats.md`
**Requirement**: `TR-combat-001`, `TR-combat-002`, `TR-combat-003`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0004: Détection des coups : zones actives balayées par la physique
**ADR Decision Summary**: Détection par requêtes de forme sur calques dédiés pendant la phase active, registre « déjà touché » par attaque ; dégâts résolus par `Combat.apply(DamagePacket, Hurtbox)`.
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: HIGH

---

## Acceptance Criteria

- [x] CA-01 : base 10 → 10 ; base 0 → aucun événement ; arrondi à 0 → 1
- [x] CA-02 : cible invulnérable, morte ou alliée ignore le coup
- [x] CA-03 : résistance physique +0,15 → 17 ; armure plafonnée à 60 %
- [x] CA-04 : phases 3/3/8 et 6/4/10 ticks
- [x] CA-06 : règle d'interruption (jamais un Élite)
- [x] CA-07 : étourdissement 15 ticks, invulnérabilité 36 ticks depuis l'impact
- [x] CA-08 : dégâts d'un projectile renvoyé
- [x] CA-10 : la micro-pause ne raccourcit jamais

---

## Implementation Notes

`src/gameplay/combat/combat_math.gd` : fonctions pures. Le critique est tiré par l'appelant (flux `combat`). Les types de dégâts et résistances sont des paramètres ; le catalogue des types reste à définir.

---

## Files

- `src/gameplay/combat/combat_math.gd`
- `tests/unit/combat/combat_math_test.gd`

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2, 2026-11-08)

---

## Dependencies

- Depends on: None
- Unlocks: stories 002 à 005
