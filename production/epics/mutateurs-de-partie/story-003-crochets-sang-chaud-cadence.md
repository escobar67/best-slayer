# Story 003: Crochets Sang Chaud et Cadence Folle

> **Epic**: Mutateurs de partie
> **Status**: Complete
> **Layer**: Feature
> **Type**: Integration
> **Estimate**: 2h
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/mutateurs-de-partie.md` — R3, R5 ; F3 ; CA-03, CA-04 ; Edge Case « mutateur de recharge + objet de recharge »
**ADR Governing Implementation**: ADR-0008, ADR-0011, ADR-0006
**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] Sang Chaud : les dégâts subis par les joueurs sont multipliés par 1,5 (`damage_taken_mult +0,5 add`) (CA-03)
- [x] Sang Chaud : chaque kill soigne le héros tueur de 2 % de ses PV max, sans dépasser le maximum (CA-03)
- [x] Les ennemis ne se soignent pas et ne subissent pas ×1,5 ; un héros mort n'est pas soigné (CA-03)
- [x] Cadence Folle : recharges du dash et de la compétence −40 % pour les héros, durées d'attaque −40 % pour les ennemis
- [x] Cadence Folle + objets de recharge : plancher 0,3 et plafond 2,0 de la formule des recharges respectés (CA-04)
- [x] Les valeurs viennent de `mutators.json` (`on_kill_heal_pct`, modificateurs)

---

## Implementation Notes

Le crochet de règle vit dans le `MatchServer` (`_on_mutator_kill`, écouteur de `Combat.events().killed`) et ne nomme aucun mutateur : il lit `on_kill_heal_pct`. Les dégâts subis passent par la stat `damage_taken_mult`, lue dans `incoming_multiplier` du héros. Les ennemis lisent `attack_cooldown_mult` (stat de type `cooldown`) à l'apparition : `recover_time` et `fire_interval` sont mis à l'échelle.

---

## Files

- src/gameplay/match/match_server.gd
- src/gameplay/mutators/mutator_set.gd
- tests/unit/mutators/mutator_set_test.gd
- tests/integration/mutators/mutator_hooks_test.gd

---

## Test Evidence

**Story Type**: Integration
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — mutator_hooks_test.gd (9, dans l'arène réelle), mutator_set_test.gd (14) ; dossiers mutators : 43 cas verts

---

## Dependencies

- Depends on: 002
- Unlocks: —

---

## Completion Notes (2026-11-12, session autonome)

- Le soin va au héros dont le coup tue (`packet.source`). Un kill par une zone ou un projectile dont la source n'est pas le héros lui-même ne soigne pas ; même règle que l'objet vampirique existant.
- Cadence Folle côté ennemis accélère la récupération après attaque (`recover_time`) et la cadence de tir du Tireur (`fire_interval`). Le Pétard n'a pas de recharge. Les recharges internes des boss ne sont pas touchées (chaque boss a les siennes) : à étendre si la règle doit se sentir contre un boss.
- Le temps de préparation (télégraphe) des ennemis n'est volontairement pas raccourci : la lisibilité des attaques prime.
