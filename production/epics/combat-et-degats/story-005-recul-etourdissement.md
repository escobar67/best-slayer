# Story 005: Recul, étourdissement et invulnérabilité du héros

> **Epic**: Combat & dégâts
> **Status**: Complete
> **Layer**: Core
> **Type**: Integration
> **Estimate**: M
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-09

## Context

**GDD**: `design/gdd/combat-et-degats.md`
**Requirement**: `TR-combat-002`, `TR-controleur-005`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0004: Détection des coups : zones actives balayées par la physique
**ADR Decision Summary**: Détection par requêtes de forme sur calques dédiés pendant la phase active, registre « déjà touché » par attaque ; dégâts résolus par `Combat.apply(DamagePacket, Hurtbox)`.
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: HIGH

---

## Acceptance Criteria

- [x] Le héros touché est étourdi 15 ticks et invulnérable 36 ticks depuis l'impact (CA-07)
- [x] Recul selon F5 ; interface imposée au contrôleur (`apply_stagger`, `apply_knockback`, `set_slowed`, `face_direction`)

---

## Implementation Notes

Le code actuel de `player.gd` (`take_hit`, `_stagger_left`, `_hurt_left`) est en secondes : à convertir en ticks avec l'accord de Juan David.

---

## Files

- `src/gameplay/player/player.gd`
- `tests/integration/combat/`

---

## Test Evidence

**Story Type**: Integration
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2, 2026-11-09) — tests/integration/controller/hit_reaction_test.gd

---

## Dependencies

- Depends on: story-002-damage-packet-et-apply.md
- Unlocks: None

---

## Completion Notes

**Réalisé :**
- Héros touché : étourdi 15 ticks, invulnérable 36 ticks depuis l'impact (compteurs en ticks, mêmes durées qu'avant en secondes).
- Interface du contrôleur : `apply_stagger`, `apply_knockback` (F5 : K × (1 − résistance, plafond 0,8), décélération 30 m/s²), `set_slowed`, `face_direction`.
