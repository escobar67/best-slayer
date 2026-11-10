# Story 004: Les 4 types du MVP et leurs contres de maîtrise

> **Epic**: IA ennemie
> **Status**: Complete
> **Layer**: Feature
> **Type**: Integration
> **Estimate**: 6h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-10

## Context

**GDD**: `design/gdd/ia-ennemie.md` (Les 4 types du MVP ; Core Rules 3, 5 ; F4, F5 ; valeurs de base ; CA-02, CA-06,
CA-07, CA-08, CA-09)
**Requirement**: `TR-ia-001`, `TR-ia-002`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0003 / ADR-0004
**ADR Decision Summary**: base commune + données ; détection des coups par requêtes de forme balayées, un coup par cible,
le dash (invulnérabilité vérifiée par `Combat.apply`) traverse.
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: MEDIUM (ADR-0004, requêtes de forme Jolt) — API déjà utilisée par `hit_query.gd`

---

## Acceptance Criteria

- [x] **CA-02** — Un Rouillard qui bondit à travers un héros le touche exactement 1 fois ; s'il dashe (invulnérable)
      pendant le bond, 0.
- [x] **CA-06** — Un Cracheur sans ligne de vue ne tire pas et se repositionne (orbite puis, après `los_reposition_after`
      = 3 s, rapprochement direct) ; avec ligne de vue, il tire.
- [x] **CA-07** — Un orbe renvoyé : vitesse ×1,8, dégâts ×2 sur les ennemis, ne touche plus aucun héros.
- [x] **CA-08** — Bastion : 10 dégâts de face → 2, de dos → 10, explosion de face → 10 (avant armure et résistances) ;
      bouclier inactif pendant la récupération (dos exposé).
- [x] **CA-09** — Pétard tué avant sa mèche : pas d'explosion ; tué pendant : explosion (au tick suivant, voir décision)
      qui touche héros ET ennemis à 3 m (30 feu) ; les dégâts aux ennemis sont crédités au tueur (ou au héros qui l'a
      repoussé dans les 2 dernières s).
- [x] Types de dégâts du GDD : Rouillard et Bastion physique, Cracheur faille, Pétard feu ; résistances notables du GDD
      dans `enemies.json` (`resist`).
- [x] Plus aucune valeur de gameplay en dur dans les scripts de types (recul, durées actives, récupération du Cracheur,
      recharge initiale, inversion d'orbite, durée de vie de l'orbe…).

---

## Implementation Notes

- Nouveau `src/gameplay/enemies/enemy_rules.gd` (pur) : bouclier F4, crédit F5, décision d'explosion du Pétard.
- Scène d'essai pour l'intégration : `tests/integration/enemies/enemy_test_arena.gd` (sol, héros factice sur le calque 2).

---

## Files

- src/gameplay/enemies/enemy_rules.gd (nouveau), enemy.gd, enemy_ranged.gd, bastion.gd, petard.gd, projectile.gd,
  enemy_base.gd
- assets/data/enemies.json
- tests/unit/enemies/bastion_shield_test.gd, tests/unit/enemies/petard_test.gd, tests/unit/enemies/reflect_test.gd
- tests/integration/enemies/enemy_test_arena.gd, melee_hit_once_test.gd, spitter_los_test.gd, petard_blast_test.gd

---

## Test Evidence

**Story Type**: Integration
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-10) — unitaires : `tests/unit/enemies/bastion_shield_test.gd` (4), `tests/unit/enemies/petard_test.gd` (6) ; intégration (arène d'essai avec physique réelle) : `tests/integration/enemies/melee_hit_once_test.gd` (2, CA-02), `spitter_los_test.gd` (5, CA-06 et CA-07), `petard_blast_test.gd` (3, CA-09). Suite complète : 310 tests, 0 échec, 1 orphan (préexistant).

---

## Dependencies

- Depends on: production/epics/ia-ennemie/story-001-squelette-commun.md,
  production/epics/ia-ennemie/story-003-ciblage-par-menace.md
- Unlocks: story-005, story-006

---

## Completion Notes (2026-11-10, session autonome de Claude)

- `src/gameplay/enemies/enemy_rules.gd` (pur) : `shield_multiplier` (F4), `is_frontal`, `petard_explodes_on_death`,
  `blast_credit` (F5). `bastion.incoming_multiplier` délègue à la règle pure.
- Rouillard : un seul coup par bond (`_has_hit`, capsule balayée ADR-0004), le dash traverse (invulnérabilité vérifiée
  par `Combat.apply`) — déjà présent, désormais prouvé par un test d'intégration.
- Cracheur : ligne de vue relevée aux ticks de décision ; sans ligne de vue, il ne tire pas, contourne en orbite pleine
  vitesse puis, après `los_reposition_after` (3 s), se rapproche directement. Orbe : type `faille`, durée de vie et
  multiplicateurs de renvoi lus dans `enemies.json` ; l'orbe renvoyé crédite le héros (`source`).
- Pétard : explosion différée au tick suivant (`physics_frame`, une fois) quand il est tué pendant sa mèche ; dégâts aux
  ennemis crédités au tueur ou au dernier héros qui l'a repoussé (≤ 2 s) ; type `feu`. Base : `last_pusher` /
  `last_push_at` enregistrés à chaque coup de héros avec recul.
- Base : `damage_type` par type (`enemy_opts` le transmet), `blast(..., credit, type)`.
- Données (`enemies.json`) : `damage_type` et `resist` des 4 types (Rouillard feu −20 %, Cracheur foudre −25 %, Bastion
  physique +25 %, Pétard feu +50 %, valeurs du GDD), `los_reposition_after`, `projectile_lifetime`,
  `reflect_speed_mult`, `reflect_damage_mult` (Cracheur), `knockback`, `credit_window` (Pétard).
- Fixtures d'intégration réutilisables : `tests/integration/enemies/fixtures/enemy_test_arena.gd` (sol, murs, apparition)
  et `dummy_hero.gd` (héros factice calque 2 qui compte les coups).
- **Décisions** : (1) « explosion immédiate » du Pétard tué pendant sa mèche = au tick suivant (16 ms), pour respecter la
  règle de chaîne « une explosion par tick » sans cas particulier ; (2) « se déplacer vers le point le plus proche qui a
  une ligne de vue » est approché par orbite puis rapprochement direct (pas de recherche de point sur la navigation,
  aucune NavigationMesh dans l'arène actuelle) ; (3) les résistances sont prises au pied de la lettre du tableau du GDD
  (valeur négative = faiblesse) ; (4) **effet en jeu** : le Bastion encaisse 25 % de moins en physique en plus de ses
  40 d'armure, les orbes font des dégâts de faille et l'explosion du Pétard des dégâts de feu (les résistances du héros
  par type s'appliquent désormais).
- Écart restant : l'orbe renvoyé crédite le premier héros du groupe (`projectile._player`), pas forcément celui qui l'a
  renvoyé — `reflect()` est appelé depuis `player.gd` (hors périmètre) sans paramètre de héros.
