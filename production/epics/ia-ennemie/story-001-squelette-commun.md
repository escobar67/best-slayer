# Story 001: Squelette commun des ennemis (phases, autorité, rythme de pensée)

> **Epic**: IA ennemie
> **Status**: Complete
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

- [x] Une table de transitions explicite et testée décrit les phases communes *Apparition → Déplacement → Préparation →
      Active → Récupération*, avec *Étourdi* et *Mort* possibles depuis toute phase vivante ; toute transition hors table
      est refusée.
- [x] Les 4 types (Rouillard, Cracheur, Bastion, Pétard) utilisent ces phases communes au lieu de leurs états propres ;
      chaque changement émet `ai_phase_changed(phase, tick)` et mémorise `phase_start_tick`.
- [x] *Apparition* dure `spawn_time` (0,3 s) sans aucune attaque ni déplacement.
- [x] `stun(durée)` met un ennemi en *Étourdi* (immobile, sans attaque), puis il revient en *Déplacement*.
- [x] L'IA ne tourne que sur le serveur (`Rng.is_authority()`) ; un client ne décide rien.
- [x] Rythme de pensée : les décisions (déclencher une attaque, changer de cible) tournent tous les `decision_interval`
      ticks (3 → 20 Hz), décalés d'un ennemi à l'autre ; mouvement et zones actives à 60 Hz.
- [x] Un ennemi sous la limite de l'arène pendant `out_of_arena_delay` (1 s) est tué sans gemme.
- [x] Les boss (qui héritent de la base) gardent leur propre machine à états, sans régression.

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
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-10) — `tests/unit/enemies/enemy_phases_test.gd` (8 tests, table de transitions, 20 Hz), `tests/unit/enemies/enemy_skeleton_test.gd` (6 tests : Apparition 0,3 s, Étourdi, signal + `phase_start_tick`, transition refusée, client sans IA, Mort). Suite complète : 268 tests, 0 échec, 1 orphan (préexistant).

---

## Dependencies

- Depends on: —
- Unlocks: story-002, story-003, story-004, story-005, story-006

---

## Completion Notes (2026-11-10, session autonome de Claude)

- `src/gameplay/enemies/enemy_phases.gd` : enum `Phase` (SPAWN, MOVE, WINDUP, ACTIVE, RECOVER, STUNNED, DEAD), table
  `TRANSITIONS`, `can_transition`, `is_acting`, `is_decision_tick`.
- `enemy_base.gd` : `ai_phase`, `phase_time`, `phase_start_tick`, `ticks_alive`, `set_phase()` (refuse et avertit hors
  table), `stun()`, `is_decision_tick()`, crochet `_on_phase_entered()` (efface le télégraphe), garde
  `Rng.is_authority()` en tête de `_physics_process`, sortie d'arène après 1 s sous `out_of_arena_y`.
- Les 4 types n'ont plus d'enum propre : Rouillard (bond = Active), Cracheur (tir = Active d'un tick), Bastion (coup de
  bouclier = Active de `slam_time`), Pétard (mèche = Préparation, explosion = Active → Mort).
- Données : `enemies.json` → bloc `ai` (`spawn_time`, `decision_interval`, `out_of_arena_y`, `out_of_arena_delay`) ;
  valeurs sorties du code : `stop_distance`, `knockback` (Rouillard), `recover`, `first_shot_delay`, `fire_jitter`,
  `strafe_flip_chance` (Cracheur), `slam_time` (Bastion). `data_manifest.json` exige désormais `enemies.ai`.
- **Décisions** : (1) signal nommé `ai_phase_changed(phase, tick)` et méthode `set_phase` car `phase_changed`, `state`
  et `_enter` existent déjà dans `boss_base.gd` ; (2) les boss n'utilisent pas l'Apparition/Étourdi communs
  (`_uses_skeleton()` = pas dans le groupe `boss`) pour ne pas décaler leur INTRO ; (3) le rythme de décision compte les
  ticks depuis l'apparition (`ticks_alive % 3`) — réparti et déterministe, sans compteur global ; seules les décisions
  (déclencher une attaque, changer de cible) sont à 20 Hz, la fin d'une préparation reste au tick près ;
  (4) `tick` = `Engine.get_physics_frames()` en attendant la réplication réseau (aucune synchronisation d'ennemis
  n'existe encore, ADR-0015).
- Écart restant : le GDD prévoit `EnemyAttack` (ressource) + `AttackRunner` (TR-ia-001) ; chaque type joue encore ses
  phases dans `_think()`. Non bloquant pour les critères du GDD.
