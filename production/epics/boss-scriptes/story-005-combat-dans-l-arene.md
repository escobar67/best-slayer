# Story 005: Combat de boss dans l'arène (vagues, récompense, victoire, autorité)

> **Epic**: Boss scriptés
> **Status**: Complete
> **Layer**: Feature
> **Type**: Integration
> **Estimate**: 4h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-10

## Context

**GDD**: `design/gdd/boss-scriptes.md` — R2, R9, R11, Interactions (Vagues R11, Gestion de partie), table du Contremaître ; CA-02, CA-08, CA-09, CA-10
**Requirement**: `TR-boss-001`, `TR-boss-002`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0004 / ADR-0006 / ADR-0011
**ADR Decision Summary**: dégâts par `Combat.apply` (serveur seul) ; MatchServer seul décide de la victoire
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: MEDIUM

---

## Acceptance Criteria

- [x] Pendant les 2 s d'entrée, aucun dégât n'est pris et le boss n'attaque pas (CA-02)
- [x] Pendant le combat, aucune vague ne démarre ; le boss de 20:00 attend la mort du premier
- [x] Onde du marteau : héros au sol dans l'anneau → 25 dégâts bruts (avant armure) ; héros en l'air → 0 (CA-08)
- [x] Mort d'un boss de 10:00 : offre dont toutes les cartes sont au moins épiques, vagues qui reprennent après la pause de 6 s (CA-09)
- [x] Mort du Grand Recycleur : victoire émise une seule fois (CA-10)
- [x] Hors serveur, le boss ne décide rien et ne tire aucun hasard (autorité ADR-0006)

---

## Implementation Notes

Tests d'intégration dans l'arène réelle (`arena.tscn`), boss lancé par le directeur de vagues.

---

## Files

- src/gameplay/bosses/boss_base.gd
- tests/integration/bosses/boss_fight_test.gd

---

## Test Evidence

**Story Type**: Integration
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-10) — tests/integration/bosses/boss_fight_test.gd (`test_intro_two_seconds_invulnerable_and_no_attack`, `test_no_wave_and_no_second_boss_while_first_is_alive`, `test_hammer_shockwave_hits_grounded_hero_but_not_jumping_one`, `test_mid_boss_death_gives_epic_offer_then_waves_resume`, `test_final_boss_death_emits_victory_once`, `test_client_boss_takes_no_decision_and_no_damage`) ; tests/unit/bosses/boss_shockwave_test.gd

---

## Dependencies

- Depends on: Story 001, 002, 003, 004
- Unlocks: Story 006

---

## Completion Notes (2026-11-10, session autonome de Claude)

- Tests d'intégration dans l'arène réelle (`arena.tscn`, boss lancé par `WaveManager._spawn_boss` / `_start_mid_boss`) : entrée invulnérable sans attaque (CA-02), vagues gelées et boss de 20:00 en attente pendant le combat (R11), onde du marteau au sol / en l'air (CA-08), offre ≥ épique puis reprise des vagues après la pause (CA-09), victoire unique à la mort du Grand Recycleur (CA-10), boss inerte hors serveur.
- **Autorité (ADR-0006)** : `BossBase._think` ne fait plus rien quand `Rng.is_authority()` est faux. Avant, un client aurait appelé `Rng.stream("boss")` (refusé → `null`) et planté au premier tirage. Les dégâts étaient déjà refusés côté client par `Combat.apply`.
- Onde de choc : le filtre « au sol dans la bande » passe par `BossRules.ring_hits` (testé en logique). Les 25 dégâts bruts sont réduits par l'armure du héros comme tout coup physique (Combat F1) : le test compare au résultat de `CombatMath.resolve_damage`, pas à 25 net. Le passage en dash repose sur l'invulnérabilité du dash, déjà vérifiée par `Combat.apply` (non retesté ici).
- Comportements déjà présents dans le prototype et confirmés sans modification : arrêt des vagues (phase `BOSS` du directeur), offre épique (`LevelUpUI.open_boss_offer`), pause de 6 s, `MatchServer.win()` à la mort du boss final.
- CA-13 en scène (rejouer un combat entier avec les mêmes entrées) : non automatisé — les entrées du héros ne sont pas encore rejouables headless ; couvert en logique (story 001).
- Les tests contournent le délai anti-clic de l'offre (`_opened_ms`) pour valider une carte sans attendre.
