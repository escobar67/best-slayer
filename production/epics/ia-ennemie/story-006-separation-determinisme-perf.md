# Story 006: Séparation des groupes, déterminisme et budget de performance

> **Epic**: IA ennemie
> **Status**: Complete
> **Layer**: Feature
> **Type**: Integration
> **Estimate**: 4h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-10

## Context

**GDD**: `design/gdd/ia-ennemie.md` (Core Rules 6, 9, 11 ; Tuning Knobs ; CA-12, CA-13, CA-14)
**Requirement**: `TR-ia-004`, `TR-ia-006`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0007 / ADR-0012
**ADR Decision Summary**: tout le hasard de l'IA dans `enemy_ai` ; plafond de 60 ennemis vivants dans le budget d'image.
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: MEDIUM (ADR-0012)

---

## Acceptance Criteria

- [x] **CA-13** — 20 Rouillards autour d'un héros : après 1 s de poursuite, aucune paire de centres à moins de
      `separation_distance` (1,2 m, tolérance 0,1 m).
- [x] **CA-12** — même graine, mêmes entrées → mêmes décisions de l'IA (phases et ticks, durées de préparation, sens
      d'orbite, affixes) ; aucun `randf()` / `randi()` / `RandomNumberGenerator.new` dans `src/gameplay/enemies/`.
- [x] **CA-14** — 60 ennemis vivants, 600 ticks : coût moyen de l'IA mesuré et consigné (cible < 2 ms par tick sur la
      machine cible).

---

## Implementation Notes

- Nouveau `src/gameplay/enemies/separation.gd` (pilotage pur : poussée proportionnelle au chevauchement, et composante
  de poursuite vers un voisin trop proche annulée → les ennemis « font la queue »).
- Positions des ennemis lues une fois par tick (cache statique) pour rester en O(n²) léger à 60 ennemis.
- Mesure : compteur statique opt-in `EnemyBase.profile_ai` (désactivé en jeu).

---

## Files

- src/gameplay/enemies/separation.gd (nouveau), enemy_base.gd
- assets/data/enemies.json
- tests/unit/enemies/separation_test.gd, tests/integration/enemies/separation_test.gd,
  tests/integration/enemies/ai_determinism_test.gd, tests/integration/enemies/ai_perf_test.gd (nouveaux)

---

## Test Evidence

**Story Type**: Integration
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-10) — `tests/unit/enemies/separation_test.gd` (5), `tests/integration/enemies/separation_test.gd` (CA-13), `tests/integration/enemies/ai_determinism_test.gd` (2, CA-12), `tests/integration/enemies/ai_perf_test.gd` (CA-14 : 1,31 à 1,41 ms/tick mesurées, seuil 2 ms). Suite complète : 329 tests, 0 échec, 1 orphan (préexistant).

---

## Dependencies

- Depends on: production/epics/ia-ennemie/story-001 à story-005
- Unlocks: —

---

## Completion Notes (2026-11-10, session autonome de Claude)

- `src/gameplay/enemies/separation.gd` (pur) : `steer()` — composante de la vitesse voulue dirigée vers un voisin à
  moins de `separation_distance × separation_lookahead` annulée (deux passes), puis poussée proportionnelle au
  chevauchement × `separation_gain` ; `min_pair_distance()`, `cell_of()`.
- `enemy_base.gd` : `_separate()` appliqué à la vitesse voulue de tout ennemi du squelette (pas aux boss), avec une
  grille de voisinage statique reconstruite une fois par tick (cellules de `separation_cell`) ; réglages lus une seule
  fois à l'apparition (plus de recherche de dictionnaire par tick) ; compteur de mesure opt-in
  `EnemyBase.profile_ai` / `profile_usec` (désactivé en jeu, exclut `move_and_slide`).
- Données : `ai.separation_distance` 1,2, `ai.separation_gain` 12, `ai.separation_lookahead` 1,25,
  `ai.separation_cell` 2,0. Valeurs choisies par simulation (anneaux 2/3 m et 3/5 m, 60 et 120 ticks : distance mini
  ≥ 1,166 m) avant le test en moteur.
- **Bug évité** : une première grille rangeait des `PackedVector3Array` dans un `Array` — copiés à la lecture, donc
  aucun voisin trouvé ; le test d'intégration CA-13 l'a montré (0,80 m) et la mesure de perf était faussement basse.
  Corrigé (tableaux non typés), le test passe (≥ 1,1 m).
- **Mesure CA-14** (VM Linux de l'agent, Godot 4.7.2 headless en mode debug `-d`, d'autres agents tournant en
  parallèle) : 60 ennemis **vivants pendant toute la mesure** (Rouillards, Cracheurs, Bastions — sans Pétard, dont les
  explosions vident l'arène), 600 ticks en 6 fenêtres : **médiane 1,31 à 1,41 ms/tick** selon les passages (seuil 2 ms ;
  le test retient la médiane des fenêtres pour ne pas échouer sur un pic de charge externe). Première version mesurée
  à 1,89 ms : optimisations faites — contacts de séparation recalculés à 20 Hz (aux ticks de décision) et réappliqués
  entre deux, liste des héros vivants partagée par tick, réglages copiés à l'apparition. À confirmer sur la machine
  cible (PC Windows de Juan David) et en build release.
- CA-12 : deux parties de 240 ticks avec la même graine (7 ennemis, 4 types, 1 Élite à affixe tiré) produisent un
  journal identique (phases et ticks, affixes, sens d'orbite, état final du flux `enemy_ai`) ; le dossier
  `src/gameplay/enemies/` ne contient aucun appel de hasard global (vérifié par le test, en plus du lint global
  `tests/unit/rng/rng_lint_test.gd`).
- **Décisions** : (1) la séparation s'applique aussi pendant le bond (Active) : un Rouillard ne bondit pas à travers un
  congénère — lisibilité d'abord ; (2) la distance mini est multipliée par la taille de l'Élite (1,92 m autour d'un
  Élite) ; l'anticipation autour d'un Élite est partiellement tronquée par la cellule de 2 m (acceptable) ; (3) la
  graine de 3 vagues complètes du critère est ramenée à une composition fixe de 7 ennemis sur 4 s : les Vagues sont
  hors périmètre (autre agent) et leur propre déterminisme est testé dans `tests/unit/waves/`.
