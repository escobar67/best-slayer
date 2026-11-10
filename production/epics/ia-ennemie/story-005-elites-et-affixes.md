# Story 005: Élites et affixes

> **Epic**: IA ennemie
> **Status**: Ready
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

- [ ] **CA-10** — F3 : un Rouillard Élite à la vague 1 a `PV_type × 5` (150), `dégâts × 1,5` (22,5), `XP × 8`,
      taille ×1,6, `kr` 0,7 et exactement 1 affixe affiché (si les Vagues n'en donnent pas, un affixe est tiré dans
      `spawns`).
- [ ] Les modificateurs propres au Rouillard Élite (préparation ×1,4, portée ×1,4, zone ×1,6, bond ×1,1, vitesse ×0,85)
      et au Pétard Élite (rayon ×1,3) viennent de `enemies.json` (`elite_mods`), plus du code.
- [ ] **CA-11** — Incendiaire : chaque attaque laisse un sol en feu de 1,5 m, 3 s, 6 feu/s, marqué 0,3 s avant ;
      Instable : à la mort, cercle bleu puis explosion de foudre (3,5 m, 25 foudre) 0,8 s après.
- [ ] Rapide : vitesse ×1,35, préparations ×0,85 (jamais sous 0,4 s, story 002) ; Blindé : +50 armure.

---

## Files

- src/gameplay/enemies/elite_rules.gd (nouveau), enemy_base.gd, enemy.gd, petard.gd, hazard.gd
- assets/data/enemies.json
- tests/unit/enemies/elite_test.gd, tests/integration/enemies/affixes_test.gd (nouveaux)

---

## Test Evidence

**Story Type**: Logic
**Status**: [ ] `tests/unit/enemies/elite_test.gd`, `tests/integration/enemies/affixes_test.gd`

---

## Dependencies

- Depends on: production/epics/ia-ennemie/story-002-telegraphes-et-interruption.md,
  production/epics/ia-ennemie/story-004-quatre-types-et-contres.md
- Unlocks: —
