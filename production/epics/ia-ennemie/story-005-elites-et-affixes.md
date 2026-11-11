# Story 005: Élites et affixes

> **Epic**: IA ennemie
> **Status**: Complete
> **Layer**: Feature
> **Type**: Logic
> **Estimate**: 4h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-10

## Context

**GDD**: `design/gdd/ia-ennemie.md` (Core Rule 8 ; Affixes d'Élite ; F3 ; CA-10, CA-11)
**Requirement**: `TR-ia-001`, `TR-ia-004`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0003 / ADR-0007 / ADR-0008
**ADR Decision Summary**: Élite = modificateurs étiquetés sur le bloc de stats ; affixe tiré dans le flux `spawns`.
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] **CA-10** — F3 : un Rouillard Élite à la vague 1 a `PV_type × 5` (150), `dégâts × 1,5` (22,5), `XP × 8`,
      taille ×1,6, `kr` 0,7 et exactement 1 affixe affiché (si les Vagues n'en donnent pas, un affixe est tiré dans
      `spawns`).
- [x] Les modificateurs propres au Rouillard Élite (préparation ×1,4, portée ×1,4, zone ×1,6, bond ×1,1, vitesse ×0,85)
      et au Pétard Élite (rayon ×1,3) viennent de `enemies.json` (`elite_mods`), plus du code.
- [x] **CA-11** — Incendiaire : chaque attaque laisse un sol en feu de 1,5 m, 3 s, 6 feu/s, marqué 0,3 s avant ;
      Instable : à la mort, cercle bleu puis explosion de foudre (3,5 m, 25 foudre) 0,8 s après.
- [x] Rapide : vitesse ×1,35, préparations ×0,85 (jamais sous 0,4 s, story 002) ; Blindé : +50 armure.

---

## Files

- src/gameplay/enemies/elite_rules.gd (nouveau), enemy_base.gd, enemy.gd, petard.gd, hazard.gd
- assets/data/enemies.json
- tests/unit/enemies/elite_test.gd, tests/integration/enemies/affixes_test.gd (nouveaux)

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-10) — `tests/unit/enemies/elite_test.gd` (7 tests, CA-10 sur la règle pure ET sur un Rouillard Élite instancié), `tests/integration/enemies/affixes_test.gd` (3 tests, CA-11 : sol en feu marqué 0,3 s puis 3 feu par 0,5 s ; foudre 25 entre 45 et 51 ticks après la mort). Suite complète : 320 tests, 0 échec, 1 orphan (préexistant).

---

## Dependencies

- Depends on: production/epics/ia-ennemie/story-002-telegraphes-et-interruption.md,
  production/epics/ia-ennemie/story-004-quatre-types-et-contres.md
- Unlocks: —

---

## Completion Notes (2026-11-10, session autonome de Claude)

- `src/gameplay/enemies/elite_rules.gd` (pur) : `elite_stats` (F3), `type_mod` (modificateurs propres au type),
  `ensure_affix` (exactement un affixe ; tirage de secours dans `spawns`, clés triées).
- `enemy_base.gd` : `_make_elite` s'appuie sur la règle pure ; `elite_mod(key)` pour les types ; affixe de secours si les
  Vagues n'en donnent pas ; zones Incendiaire / Instable avec type de dégâts, intervalle de brûlure et recul lus dans les
  données.
- `enemy.gd` / `petard.gd` : plus aucun multiplicateur d'Élite en dur (`elite_mods` dans `enemies.json`).
- `hazard.gd` : `damage_type` (l'explosion Instable fait enfin des dégâts de **foudre**, pas de feu), `tick_interval`,
  `burst_knockback`.
- Données : `types.rouillard.elite_mods`, `types.petard.elite_mods`, `elite.affixes.incendiaire.pool_tick` /
  `damage_type`, `elite.affixes.instable.knockback` / `damage_type`.
- **Écart GDD ↔ données signalé (non tranché ici)** : CA-10 et le GDD XP disent « 8 XP » pour un Rouillard Élite
  (XP de base 1) ; `enemies.json` donne `xp: 2` au Rouillard (et au Cracheur), calé par les tests d'équilibrage
  `tests/balance/xp_pacing_test.gd`. Le test vérifie donc `XP_type × 8` (16 aujourd'hui) ; changer l'XP de base relève
  de l'équilibrage XP, pas de l'IA.
- Non fait (Visual/Feel, hors critères testables) : traînée de vitesse de Rapide, chiffres de dégâts gris de Blindé,
  icône d'affixe (seul le nom en couleur est affiché).
