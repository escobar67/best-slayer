# Story 004: Signaux de combat (hit_landed, damage_taken, killed…)

> **Epic**: Combat & dégâts
> **Status**: In Review
> **Layer**: Core
> **Type**: Integration
> **Estimate**: M
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-09

## Context

**GDD**: `design/gdd/combat-et-degats.md`
**Requirement**: `TR-combat-004`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0004: Détection des coups : zones actives balayées par la physique
**ADR Decision Summary**: Détection par requêtes de forme sur calques dédiés pendant la phase active, registre « déjà touché » par attaque ; dégâts résolus par `Combat.apply(DamagePacket, Hurtbox)`.
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: HIGH

---

## Acceptance Criteria

- [ ] Les événements sont émis une fois par coup et écoutés par XP, Objets, Feedback, Audio et HUD
- [ ] Une base à 0 n'émet aucun événement (CA-01)

---

## Implementation Notes

Signaux portés par `Combat` (ADR-0002), jamais de référence à l'interface.

---

## Files

- `src/gameplay/combat/combat.gd`
- `tests/integration/combat/`

---

## Test Evidence

**Story Type**: Integration
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2, 2026-11-09) — tests/unit/combat/combat_events_test.gd

---

## Dependencies

- Depends on: story-002-damage-packet-et-apply.md
- Unlocks: None

---

## Implementation Status (2026-11-09)

**Réalisé :**
- Bus `Combat.events()` : `attack_started`, `hit_landed`, `damage_taken`, `crit`, `killed` (une seule fois), `interrupted`, `projectile_reflected` ; émis une fois par coup par `Combat.apply` et le héros.
- Base nulle : aucun événement (CA-01, test).

**Écarts / points à suivre :**
- **Reste** : brancher les écouteurs (XP, Objets, Feedback, Sons, HUD) sur ces événements à la place des appels directs actuels — c'est pourquoi la story reste en revue.
