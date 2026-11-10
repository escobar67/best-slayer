# Story 001: Sélection des attaques et télégraphes

> **Epic**: Boss scriptés
> **Status**: Complete
> **Layer**: Feature
> **Type**: Logic
> **Estimate**: 4h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-10

## Context

**GDD**: `design/gdd/boss-scriptes.md` — R3, R4, R5 (rythme), F3 ; CA-03, CA-04, CA-13 (volet logique)
**Requirement**: `TR-boss-002`, `TR-boss-003`, `TR-boss-004`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0003 / ADR-0006 / ADR-0007
**ADR Decision Summary**: `BossBase extends EnemyBase` ; simulation en ticks à 60 Hz ; hasard du flux `boss` uniquement
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] À chaque fin de récupération, tirage pondéré (flux `boss`) parmi les attaques **prêtes** de la phase courante : recharge écoulée, phase dans `[min_phase, max_phase]`, distance dans `[min_range, max_range]` (CA-04)
- [x] Jamais la même attaque 3 fois de suite ; la dernière attaque voit son poids × 0,5 (F3)
- [x] Aucune attaque prête → le boss se repositionne 0,5 s, sans consommer de tirage (F3)
- [x] Toute préparation dure au moins 30 ticks (0,5 s), même si la donnée est plus courte (R3, CA-03)
- [x] Récupération raccourcie à chaque phase (× 0,8 par phase, réglable)
- [x] Même graine + mêmes entrées → même suite d'attaques (CA-13, volet logique)
- [x] Durées de la machine à états en ticks ; aucune portée ni durée de gameplay en dur dans les boss

---

## Implementation Notes

Extraire la sélection dans un objet pur `BossAttackSelector` (recharges en ticks, historique, poids) et les règles
communes dans `BossRules`. `BossBase` délègue ; les conditions de portée codées en dur (`_can_use`) deviennent des
données (`max_range`). Phase 2 du Contremaître : « charge suivie d'un coup de marteau » via une clé `chain`.

---

## Files

- src/gameplay/bosses/boss_attack_selector.gd (nouveau)
- src/gameplay/bosses/boss_rules.gd (nouveau)
- src/gameplay/bosses/boss_base.gd, contremaitre.gd, grand_recycleur.gd
- assets/data/bosses.json (`selection`, `max_range`, `chain`, `idle_min_dist`)

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-10) — tests/unit/bosses/boss_selection_test.gd, tests/unit/bosses/boss_telegraph_test.gd, tests/integration/bosses/boss_scenes_test.gd, tests/integration/bosses/boss_fight_test.gd (`test_contremaitre_leaves_intro_and_starts_telegraphed_attack`)

---

## Dependencies

- Depends on: —
- Unlocks: Story 002, 003, 005

---

## Completion Notes (2026-11-10, session autonome de Claude)

- **Bug bloquant trouvé et corrigé** : `boss_base.gd` redéclarait `var xp_scale` (déjà dans `EnemyBase`) → erreur d'analyse sous Godot 4.7 : **aucun boss ne pouvait apparaître** (le script ne se chargeait pas). Test de régression `boss_scenes_test.gd`, vu en échec sur l'ancien code puis vert.
- `BossAttackSelector` : prêt = phase, recharge (ticks), portée, pas 3 fois de suite ; ids triés (l'ordre du JSON n'influe pas) ; aucun tirage consommé quand rien n'est prêt.
- `BossBase` : machine à états documentée (tableau en tête de fichier), durées en ticks (`_state_ticks` ; `_state_time` reste lisible en secondes pour les effets), nouvel état `REPOSITION` (F3), attaques enchaînées `chain` (toujours télégraphiées).
- Données : bloc `selection` (`repeat_weight_mult` 0,5, `max_repeats` 2, `reposition_time` 0,5, `phase_recover_mult` 0,8) ; `max_range` du marteau (9 m), de la Mâchoire (6,5 m) et du Balayage (8,5 m) remplacent les constantes du code ; `chain` charge → marteau en phase 2.
- **Écart GDD** : le GDD prévoit `assets/data/bosses/<id>.json` ; le projet garde un seul `assets/data/bosses.json` (déjà chargé par `GameData`), décision conservée.
- Volet scène de CA-13 (rejouer un combat complet) : couvert en logique ; la répétabilité d'un combat entier dépend aussi des entrées du héros (non rejouables headless aujourd'hui).
