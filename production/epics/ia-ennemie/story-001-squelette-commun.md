# Story 001: Squelette commun des ennemis (phases, autorité, rythme de pensée)

> **Epic**: IA ennemie
> **Status**: Ready
> **Layer**: Feature
> **Type**: Logic
> **Estimate**: 5h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-10

## Context

**GDD**: `design/gdd/ia-ennemie.md` (Overview, Core Rules 1, 10, 11, States and Transitions, Edge Cases)
**Requirement**: `TR-ia-001`, `TR-ia-003`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0003 / ADR-0006
**ADR Decision Summary**: une base commune légère (`EnemyBase`) que chaque type complète ; simulation à tick fixe 60 Hz,
le serveur seul fait tourner l'IA.
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: HIGH (ADR-0006) — aucune API post-cutoff utilisée (CharacterBody3D, signaux)

**Control Manifest Rules (Feature)** : ajouter un type = une scène, un script court et une entrée de données ;
jamais laisser un client décider d'un comportement de gameplay ; jamais réimplémenter vie, recul ou mort dans un boss.

---

## Acceptance Criteria

- [ ] Une table de transitions explicite et testée décrit les phases communes *Apparition → Déplacement → Préparation →
      Active → Récupération*, avec *Étourdi* et *Mort* possibles depuis toute phase vivante ; toute transition hors table
      est refusée.
- [ ] Les 4 types (Rouillard, Cracheur, Bastion, Pétard) utilisent ces phases communes au lieu de leurs états propres ;
      chaque changement émet `ai_phase_changed(phase, tick)` et mémorise `phase_start_tick`.
- [ ] *Apparition* dure `spawn_time` (0,3 s) sans aucune attaque ni déplacement.
- [ ] `stun(durée)` met un ennemi en *Étourdi* (immobile, sans attaque), puis il revient en *Déplacement*.
- [ ] L'IA ne tourne que sur le serveur (`Rng.is_authority()`) ; un client ne décide rien.
- [ ] Rythme de pensée : les décisions (déclencher une attaque, changer de cible) tournent tous les `decision_interval`
      ticks (3 → 20 Hz), décalés d'un ennemi à l'autre ; mouvement et zones actives à 60 Hz.
- [ ] Un ennemi sous la limite de l'arène pendant `out_of_arena_delay` (1 s) est tué sans gemme.
- [ ] Les boss (qui héritent de la base) gardent leur propre machine à états, sans régression.

---

## Implementation Notes

- Nouveau `src/gameplay/enemies/enemy_phases.gd` (logique pure : enum `Phase`, table `TRANSITIONS`, `can_transition`).
- `enemy_base.gd` : `ai_phase`, `phase_time`, `phase_start_tick`, `set_phase()`, `stun()`, `is_decision_tick()`,
  garde d'autorité, minuterie de sortie d'arène. Les noms `state` / `phase_changed` / `_enter` sont déjà pris par
  `boss_base.gd` : la base utilise `ai_phase`, `ai_phase_changed`, `set_phase`.
- Valeurs dans `assets/data/enemies.json` → bloc `ai`.

---

## Files

- src/gameplay/enemies/enemy_phases.gd (nouveau)
- src/gameplay/enemies/enemy_base.gd, enemy.gd, enemy_ranged.gd, bastion.gd, petard.gd
- assets/data/enemies.json
- tests/unit/enemies/enemy_phases_test.gd (nouveau)

---

## Test Evidence

**Story Type**: Logic
**Status**: [ ] Tests unitaires `tests/unit/enemies/enemy_phases_test.gd`

---

## Dependencies

- Depends on: —
- Unlocks: story-002, story-003, story-004, story-005, story-006
