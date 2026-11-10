# Story 004: Tirage des boss, entrée en scène, coop et rage

> **Epic**: Boss scriptés
> **Status**: Complete
> **Layer**: Feature
> **Type**: Logic
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-10

## Context

**GDD**: `design/gdd/boss-scriptes.md` — R1, R2 (+ cas limite « héros tous morts »), R8, R10, F4 ; CA-01, CA-11, CA-12
**Requirement**: `TR-boss-003`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0007 / ADR-0011
**ADR Decision Summary**: flux `boss` ; MatchServer propriétaire de l'horloge et de la rage
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] Boss de 10:00 et 20:00 tirés dans le flux `boss`, jamais le même deux fois ; chacun ≈ 50 % ± 3 % à 10:00 sur 1 000 graines (CA-01)
- [x] Entrée : 2 s invulnérable sans attaquer ; retardée tant qu'aucun héros n'est vivant
- [x] Rage : à 32:00 un coup de 30 fait 36 ; plafond × 2 (CA-11)
- [x] Coop N = 2 : boss de 10:00 à 8 750 PV et seuil de déséquilibre 150 (CA-12)

---

## Implementation Notes

`BossRules.pick_mid_boss` (pur) remplace le tirage inline du directeur de vagues (changement minimal dans
`wave_manager.gd`). Coop appliquée par `BossBase` à l'apparition (nombre de héros du groupe `player`).

---

## Files

- src/gameplay/bosses/boss_rules.gd, boss_base.gd
- src/gameplay/waves/wave_manager.gd (appel de `pick_mid_boss`, hors périmètre — minimal)
- assets/data/bosses.json (`coop`)

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-10) — tests/unit/bosses/boss_schedule_test.gd ; tests/integration/bosses/boss_fight_test.gd (`test_mid_bosses_from_director_use_slot_health_and_differ`, `test_intro_waits_while_no_hero_is_alive`, `test_boss_damage_uses_match_rage`)

---

## Dependencies

- Depends on: Story 001
- Unlocks: Story 005

---

## Completion Notes (2026-11-10, session autonome de Claude)

- `BossRules.pick_mid_boss` (pur) : pool trié, boss déjà vus exclus, retour à la liste complète si tout a été vu ; flux `boss` injecté. CA-01 mesuré sur 1 000 graines dérivées (SHA-256) : aucune répétition, chaque boss entre 47 et 53 % à 10:00.
- **Fichier hors périmètre touché (minimal)** : `src/gameplay/waves/wave_manager.gd` — 1 `preload` + remplacement des 6 lignes du tirage inline par `BossRules.pick_mid_boss`. Conséquence : pour une graine donnée, le boss tiré peut différer de l'ancienne version (le pool est maintenant trié) ; le déterminisme par graine est conservé.
- Coop (F4) appliquée par `BossBase._setup` : PV × `1 + 0,75 (N − 1)` (N = héros du groupe `player`), seuil de déséquilibre × `1 + 0,5 (N − 1)` (story 003). Données : bloc `coop`. En solo, rien ne change (le test d'équilibrage `boss_ttk_test.gd` reste vert).
- Entrée (cas limite) : tant qu'aucun héros n'est vivant, le compteur d'entrée reste à 0.
- Rage : aucune nouvelle logique — `boss_damage` lit déjà `MatchServer.enrage_mult()` (×1,2 à 32:00, plafond `enrage_max` = 2) ; vérifié en logique et dans l'arène.
- CA-12 est classé « en attente jusqu'à l'Alpha » dans le GDD (pas de coop jouable) : la règle est en place et testée en logique, pas en partie à 2.
