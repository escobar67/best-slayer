# Story 003: AttackRunner : phases, zone balayée, une touche par cible

> **Epic**: Combat & dégâts
> **Status**: Complete
> **Layer**: Core
> **Type**: Integration
> **Estimate**: L
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-09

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

- [x] Les attaques jouent préparation / active / récupération en ticks (CA-04)
- [x] Zone balayée sur 140° et 2,8 m, une seule touche par cible et par coup (CA-05)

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
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2, 2026-11-09) — tests/unit/combat/attack_runner_test.gd, tests/integration/arena_combat_test.gd

---

## Dependencies

- Depends on: story-002-damage-packet-et-apply.md
- Unlocks: stories 004, 005

---

## Completion Notes

**Terminé le** 2026-11-09 (session autonome, suite 231/231 verte).

**Réalisé :**
- `AttackRunner` : préparation / active / récupération en ticks (14 ticks 3/3/8, finisher 20 ticks 6/4/10), échelle par vitesse d'attaque avec plancher, fenêtre de combo de 24 ticks ouverte au début de la récupération.
- Balayage F4 : secteur par tick actif (droite → gauche, inversé au coup 2), cible très proche touchée dès le premier tick, une seule touche par cible et par coup (`HitRegistry`).

**Écarts / points à suivre :**
- Les dégâts arrivent désormais après 3 ticks de préparation (≈ 50 ms) au lieu d'être instantanés : à valider au ressenti.
- Phases lues dans `assets/data/heroes/fantassin.json` (`phases`, `finisher_phases`, `combo_window_ticks`).
