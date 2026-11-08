# Story 002: DamagePacket, Hurtbox et Combat.apply

> **Epic**: Combat & dégâts
> **Status**: Complete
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

- [x] `DamagePacket` fige la stat de dégâts au début de l'attaque
- [x] Chaque combattant a une `Hurtbox` ; `Combat.apply(packet, target)` applique `combat_math`
- [x] Le serveur seul applique les dégâts (CA-11)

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
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2, 2026-11-08) — tests/unit/combat/combat_apply_test.gd, tests/unit/combat/hit_query_test.gd, tests/integration/arena_combat_test.gd

---

## Dependencies

- Depends on: story-001-calculs-purs.md
- Unlocks: stories 003 à 005

---

## Completion Notes

**Terminé le** 2026-11-08 (session de travail autonome, suite 219/219 verte).

**Réalisé :**
- `DamagePacket` + `Combat.apply` : types de dégâts, résistances, armure en points (plafond 60 %, physique seulement), critique `crit_damage` (plus de ×2 codé en dur).
- Tous les dégâts du héros, des ennemis et des boss passent par `Combat.apply` ; détection par requêtes de formes (`HitQuery`, `HitRegistry`, ADR-0004).

**Écarts / points à suivre :**
- Pas de `hurtbox.gd` séparé : les entités exposent `combat_profile()` / `on_damage()` (et `incoming_multiplier()` en option). Interface plus légère, même contrat.
- Les hitbox incluent le rayon de la capsule cible : la portée effective est légèrement plus grande qu'avant (à revoir à l'équilibrage en jeu).
- Les zones persistantes (`hazard`) utilisent un disque : tolérance un peu plus large qu'avant.
