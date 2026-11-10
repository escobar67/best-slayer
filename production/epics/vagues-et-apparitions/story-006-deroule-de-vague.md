# Story 006: Déroulé de vague : annonces, fin de vague, boss, déterminisme (R8, R10, R11, R14)

> **Epic**: Vagues & apparitions
> **Status**: Complete
> **Layer**: Feature
> **Type**: Integration
> **Estimate**: 5h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-10

## Context

**GDD**: `design/gdd/vagues-et-apparitions.md`
**Requirement**: `TR-vagues-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0011 / ADR-0006 / ADR-0007
**ADR Decision Summary**: MatchServer seul propriétaire de l'état ; délais en ticks à 60 Hz
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: MEDIUM

---

## Acceptance Criteria

- [x] CA-08 : chaque ennemi apparaît exactement `marker_ticks` (36) ticks après son cercle, à la même position ; aucun ennemi sans cercle
- [x] CA-09 : une vague terminée par le temps annule sa file ; les survivants restent et comptent dans le plafond de la vague suivante
- [x] Fin de vague au nettoyage : seuls les ennemis de la vague en cours comptent (les survivants d'une vague précédente ne la bloquent pas)
- [x] CA-10 : à l'heure du boss, la file et les cercles en cours sont annulés, plus aucune apparition jusqu'à sa mort, puis pause et vague suivante (marquée « après boss »)
- [x] CA-13 : même graine → mêmes compositions, types de vague, Élites, affixes et positions sur 10 vagues ; aucun appel de hasard global dans `src/gameplay/waves/`
- [x] Aucun héros vivant : les apparitions sont suspendues, l'horloge de la vague continue

---

## Implementation Notes

Annonces en ticks dans `_physics_process` (plus de `Tween` pour la logique : le cercle n'est plus que l'image), suivi des ennemis par vague, signaux `spawn_announced` et `enemy_spawned`.

---

## Files

- src/gameplay/waves/wave_manager.gd
- tests/integration/waves/wave_flow_test.gd
- tests/unit/waves/wave_determinism_test.gd

---

## Test Evidence

**Story Type**: Integration
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-10) — tests/integration/waves/wave_flow_test.gd (4 tests, arène réelle), tests/unit/waves/wave_determinism_test.gd (2 tests) ; suite complète 294 tests, 0 échec, 1 orphan (préexistant)

---

## Dependencies

- Depends on: Stories 001 à 005
- Unlocks: —

---

## Completion Notes (2026-11-10, session autonome de Claude)

- `wave_manager.gd` :
  - **Annonces en ticks** (R8) : `_announced` = `[{entry, pos, ticks, marker}]`, décompté dans `_physics_process` (`_tick_announced`), `marker_ticks = round(marker_time × 60)` = 36. Le `Tween` du cercle n'est plus que l'image (il décidait avant du moment de l'apparition, hors du tick fixe). Signaux `spawn_announced(entry, pos)` et `enemy_spawned(enemy)`.
  - **Fin de vague** (R10) : `_is_wave_cleared()` ne compte que les ennemis de la vague en cours (`_wave_alive`, méta `spawn_wave`). Avant, un seul survivant d'une vague terminée par le temps empêchait toutes les vagues suivantes de finir au nettoyage.
  - **Boss** (R11) : `_start_mid_boss` / `_start_final_boss` annulent la file **et** les cercles en cours (`_cancel_announced`) ; avant, les cercles posés juste avant le boss faisaient encore apparaître leurs ennemis.
  - Le plafond compte vivants + cercles annoncés (`WaveSchedule.spawn_room`).
  - Aucun héros vivant : pas de nouveau groupe (inchangé) ; les cercles déjà posés se résolvent.
- `arena_waves.json` : `marker_elite_scale` 1,8 (taille du cercle d'Élite, était en dur).
- **Hors périmètre, changement minimal indispensable** : `src/gameplay/bosses/boss_base.gd` redéclarait `var xp_scale := 1`, déjà déclaré dans `enemy_base.gd` (commit « next save »). Godot 4.7.2 refuse ce script (« The member "xp_scale" already exists in parent class ») : **aucun boss ne pouvait apparaître** dans la version actuelle (mi-parcours et final). Ligne supprimée, la variable héritée (float, 1,0) fait le même travail. À signaler à l'agent des boss.
- Lint : `tests/unit/waves/wave_determinism_test.gd` vérifie qu'aucun fichier de `src/gameplay/waves/` ne contient d'appel de hasard global ni de `shuffle(` ; le compte de `wave_manager.gd` dans `rng_lint_baseline.json` (1) est désormais à 0 (fichier de base non modifié : le lint n'échoue qu'à la hausse).
- `.uid` des nouveaux scripts et tests des stories 001 à 006 committés ici (générés par `--import`).
- Non couvert : bannière de vague spéciale « 2 s avant la première apparition » et couleurs des cercles par famille (Bastion reste rouge = corps à corps, conforme) — vérification visuelle à faire en jeu ; CA-14 couvert par `tests/balance/xp_pacing_test.gd`.
