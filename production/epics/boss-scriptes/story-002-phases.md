# Story 002: Phases par seuils de PV

> **Epic**: Boss scriptés
> **Status**: Complete
> **Layer**: Feature
> **Type**: Logic
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-10

## Context

**GDD**: `design/gdd/boss-scriptes.md` — R5, cas limites « gros coup » et « seuil pendant l'Étourdi » ; CA-05
**Requirement**: `TR-boss-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0003 / ADR-0006
**ADR Decision Summary**: `BossBase extends EnemyBase` + phases ; durées en ticks
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] Seuils par boss dans les données (50 % ; 66 / 33 % pour le final)
- [x] Un coup qui ferait sauter un seuil s'arrête au seuil, le reste est perdu (CA-05 : 51 % → 50 %, pas 30 %)
- [x] Au changement : 1,5 s d'invulnérabilité, onde qui repousse les héros **sans dégâts**, nouvelle liste d'attaques
- [x] Seuil atteint pendant l'Étourdi : l'Étourdi se termine d'abord, puis le changement de phase
- [x] Signal `phase_changed(phase)`

---

## Implementation Notes

Objet pur `BossPhases` (seuils, plafond des dégâts, changement différé). Recul de l'onde : déplacement des héros
dans un rayon pendant quelques ticks (comme l'aspiration du Grand Recycleur), sans paquet de dégâts.

---

## Files

- src/gameplay/bosses/boss_phases.gd (nouveau), boss_base.gd
- assets/data/bosses.json (`phase_change`)

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-10) — tests/unit/bosses/boss_phase_test.gd ; tests/integration/bosses/boss_fight_test.gd (`test_big_hit_stops_at_threshold_then_invulnerable_then_phase_two`, `test_threshold_during_stun_changes_phase_after_stun`)

---

## Dependencies

- Depends on: Story 001
- Unlocks: Story 005

---

## Completion Notes (2026-11-10, session autonome de Claude)

- `BossPhases` (pur) : seuils, plafond des dégâts au prochain seuil, `pending` pendant l'Étourdi, pas de phase au-delà de la dernière.
- `BossBase` : `phase` devient une lecture de `phases` ; `_start_phase_change()` (invulnérable `phase_transition`, secousse, cercle, onde de recul, `phase_changed`) ; fin d'Étourdi → changement de phase différé s'il y en a un.
- Onde de recul **sans dégâts** : les héros à moins de `push_radius` (8 m) sont repoussés à `push_speed` (14 m/s) pendant `push_time` (0,3 s), par déplacement direct comme l'aspiration du Grand Recycleur (pas de paquet de dégâts : `Combat.apply` ignore un coup à 0). Données : bloc `phase_change`.
- **Décision (application littérale du GDD)** : quand le seuil est atteint pendant l'Étourdi, le boss reste bloqué au seuil jusqu'à la fin de l'Étourdi, et les coups suivants ne retirent plus de PV (« le reste est perdu »). Conséquence : un Étourdi déclenché juste au-dessus d'un seuil est en partie gâché. À surveiller en test de jeu ; si c'est frustrant, l'alternative est de laisser les dégâts de l'Étourdi traverser le seuil.
- Phase 2 de la Mère-Crachat « se déplace entre 3 positions » : non implémenté (reste un déplacement orbital) — à reprendre avec le polish des boss.
