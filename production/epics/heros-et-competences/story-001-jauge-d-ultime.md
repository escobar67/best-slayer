# Story 001: Jauge d'ultime fidèle à F2

> **Epic**: Héros & compétences
> **Status**: Complete
> **Layer**: Feature
> **Type**: Logic
> **Estimate**: 2h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/heros-et-competences.md` — Core Rules R4 ; Formulas F2 ; CA-05 ; CA-06 (« les coups de l'ultime ne remplissent pas la jauge »)
**Requirement**: `TR-heros-002` (la jauge est tenue par le serveur)
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0003 / ADR-0006
**ADR Decision Summary**: composants de kit configurés par `heroes/<id>.json` ; le serveur détient l'état, les dégâts et donc les événements qui remplissent la jauge
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] Gains F2 lus dans `heroes/<id>.json` > `ultimate` : +0,5 par ennemi touché, +1 par kill, +5 par éclat de ferraille, +10 par interruption, +1 par tranche de 5 dégâts subis ; plafond 100
- [x] Les coups de l'ultime (étiquettes `ultimate.tags`) ne remplissent pas la jauge
- [x] La jauge ne se vide jamais seule, est conservée à la mort, vaut 0 en début de partie ; E ne part qu'avec la jauge pleine et la vide
- [x] Les 4 héros suivent F2 (avant : Brèche, Sévère et Demain-9 gagnaient +1 par coup et +3 par kill, valeurs par défaut du code, et leurs compétences ne remplissaient pas la jauge)
- [x] L'interruption d'une préparation ennemie rapporte +10 (gain absent avant)

---

## Implementation Notes

Modèle pur `UltimateGauge` (RefCounted) ; `player.gd` garde `ult_charge` comme propriété (lecture HUD et suspension inchangées).
Les coups passent tous par `Combat.events().hit_landed` (émis seulement par l'autorité) : un seul écouteur remplace les
six appels dispersés. `CombatEvents.interrupted` reçoit l'auteur du coup (`interrupted(target, source)`), émis par
`enemy_base.gd` au moment de l'interruption R7.

---

## Files

- src/gameplay/player/ultimate_gauge.gd (nouveau), src/gameplay/player/player.gd
- src/gameplay/combat/combat_events.gd, src/gameplay/enemies/enemy_base.gd (une ligne)
- assets/data/heroes/*.json (bloc `ultimate` : gains et `tags`)
- tests/unit/heroes/heroes_ult_charge_test.gd, tests/integration/heroes/heroes_ult_gauge_test.gd

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — 8 tests unitaires + 5 d'intégration

---

## Dependencies

- Depends on: —
- Unlocks: story-002 (règles de lancer)

---

## Completion Notes (2026-11-12, session autonome de Claude)

- **Écart GDD** : CA-05 annonce 60 points pour 20 coups + 10 kills + 1 interruption ; ce total correspond aux anciennes
  valeurs (+1/+3). Avec les valeurs F2 réduites le 2026-11-08 (+0,5/+1), le total est **30** : le test vérifie 30.
  Le texte du CA est à corriger dans le GDD.
- Décision : les 3 héros du roster reçoivent les gains F2 du Fantassin (le GDD ne donne de valeurs que pour lui).
  Leur ultime se remplit donc environ deux fois moins vite qu'avant au corps à corps, mais leur compétence compte
  maintenant. Pour revenir en arrière : changer `gain_hit` / `gain_kill` dans leur fiche.
- `gain_burst` n'est déclaré que pour le Fantassin (seul héros avec l'éclat de ferraille).
