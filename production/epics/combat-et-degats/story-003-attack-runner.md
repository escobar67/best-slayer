# Story 003: AttackRunner : phases, zone balayée, une touche par cible

> **Epic**: Combat & dégâts
> **Status**: Complete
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
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-11) — tests/unit/combat/attack_runner_test.gd, tests/integration/combat/hero_combo_phases_test.gd, tests/integration/arena_combat_test.gd

---

## Dependencies

- Depends on: story-002-damage-packet-et-apply.md
- Unlocks: stories 004, 005

## Completion Notes (2026-11-11, session autonome de Claude)

- `AttackRunner` (`src/gameplay/combat/attack_runner.gd`) : machine d'états pure en ticks (IDLE → WINDUP → ACTIVE →
  RECOVERY), tableau des transitions en tête de fichier, signal `phase_changed(phase, elapsed)`, `HitRegistry` par coup,
  secteur F4 du tick actif `k/n` (droite → gauche, inversé pour le coup 2).
- **Combo du héros migré** : 3/3/8 ticks (finisher 6/4/10), mis à l'échelle par `attack_speed` au début du coup (R6) ;
  à chaque tick actif, une requête de forme (`HitQuery.wedge`) sur le secteur du tick ; une cible collée (< 0,4 m) est
  touchée au premier tick actif ; renvoi des orbes par le même balayage (un renvoi par orbe et par coup).
- **Changement ressenti** : les dégâts tombent maintenant au 4ᵉ–6ᵉ tick (≈ 50–100 ms après le clic) et non plus
  instantanément ; le trait d'épée suit le balayage. Un clic pendant la récupération enchaîne le coup suivant
  immédiatement (fenêtre de combo de 24 ticks ouverte au début de la récupération).
- Données (`heroes/fantassin.json` → `attack`) : `phases`, `finisher_phases`, `combo_window_ticks`, `close_range`,
  `step_forward`, `finisher_step_forward` ; `combo_window` (secondes) supprimé ; `duration` gardé pour le modèle
  d'équilibrage des boss (`tests/balance/boss_ttk_test.gd`).
- Retour d'impact : son et tremblement une fois par coup ; micro-pause à chaque tick qui touche (Feedback prolonge au
  plus long, F9). « Explosion du finisher » déclenchée au premier tick actif.
- **Hors périmètre** : la migration des attaques ennemies vers `AttackRunner` (elles ont déjà leurs phases en ticks
  dans `enemy_phases.gd`) — à faire dans une story IA dédiée.
