# Story 004: Les 4 types du MVP et leurs contres de maîtrise

> **Epic**: IA ennemie
> **Status**: Ready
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

- [ ] **CA-02** — Un Rouillard qui bondit à travers un héros le touche exactement 1 fois ; s'il dashe (invulnérable)
      pendant le bond, 0.
- [ ] **CA-06** — Un Cracheur sans ligne de vue ne tire pas et se repositionne (orbite puis, après `los_reposition_after`
      = 3 s, rapprochement direct) ; avec ligne de vue, il tire.
- [ ] **CA-07** — Un orbe renvoyé : vitesse ×1,8, dégâts ×2 sur les ennemis, ne touche plus aucun héros.
- [ ] **CA-08** — Bastion : 10 dégâts de face → 2, de dos → 10, explosion de face → 10 (avant armure et résistances) ;
      bouclier inactif pendant la récupération (dos exposé).
- [ ] **CA-09** — Pétard tué avant sa mèche : pas d'explosion ; tué pendant : explosion (au tick suivant, voir décision)
      qui touche héros ET ennemis à 3 m (30 feu) ; les dégâts aux ennemis sont crédités au tueur (ou au héros qui l'a
      repoussé dans les 2 dernières s).
- [ ] Types de dégâts du GDD : Rouillard et Bastion physique, Cracheur faille, Pétard feu ; résistances notables du GDD
      dans `enemies.json` (`resist`).
- [ ] Plus aucune valeur de gameplay en dur dans les scripts de types (recul, durées actives, récupération du Cracheur,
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
**Status**: [ ] tests unitaires + tests d'intégration ci-dessus

---

## Dependencies

- Depends on: production/epics/ia-ennemie/story-001-squelette-commun.md,
  production/epics/ia-ennemie/story-003-ciblage-par-menace.md
- Unlocks: story-005, story-006
