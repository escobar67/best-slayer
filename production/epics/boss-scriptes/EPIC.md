# Epic: Boss scriptés

> **Layer**: Feature
> **GDD**: design/gdd/boss-scriptes.md
> **Architecture Module**: BossBase
> **Status**: In Review (6 stories implémentées le 2026-11-10 ; revue /story-done et test de jeu à faire)
> **Stories**: 6 (voir le tableau Stories)

## Overview

Un boss réutilise le squelette de l'IA ennemie (états, phases d'attaque de Combat, ciblage par menace, autorité serveur), avec en plus : barre de vie en haut de l'écran, phases, sélection d'attaques par poids et recharges, déséquilibre, et arrêt des vagues pendant le combat (Vagues & apparitions R11). Données : `assets/data/bosses/<id>.json`.

## Governing ADRs

| ADR | Decision Summary | Engine Risk |
|-----|------------------|-------------|
| ADR-0003: Entités de combat : base commune + composants + données | une base commune légère par famille (`EnemyBase`, `BossBase` qui en hérite, `HeroBase`), des **composants** pour les pièces réutilisables (santé, attaque par phases, kit du héros) et les valeurs… | LOW |
| ADR-0004: Détection des coups : zones actives balayées par la physique | détection par **requêtes de forme** de la physique (`PhysicsShapeQueryParameters3D` / `ShapeCast3D`) sur des calques dédiés, exécutées à chaque tick de physique pendant la phase active, avec un… | MEDIUM |
| ADR-0007: Hasard à graine : flux nommés dérivés par SHA-256 | une graine maître par partie, des flux nommés (`arena`, `waves`, `spawns`, `enemy_ai`, `boss`, `loot:<slot>`…) dont la graine est dérivée par SHA-256, chacun avec son propre… | MEDIUM |
| ADR-0011: Cycle de vie de la partie : MatchServer, phases, pause solo et fin de partie | `MatchServer` est l'unique machine d'états de la partie (mode, phases, horloge en ticks, réapparitions, victoire, défaite) ; `MatchContext` n'en est que la vue ; la pause n'existe qu'en solo et… | LOW |

## GDD Requirements

| TR-ID | Requirement | ADR Coverage |
|-------|-------------|--------------|
| TR-boss-001 | BossBase hérite d'EnemyBase ; phases par seuils de PV ; jauge de déséquilibre | ADR-0003 ✅ |
| TR-boss-002 | Toutes les attaques de boss télégraphiées au moins 30 ticks | ADR-0004 ✅ |
| TR-boss-003 | Choix des boss et des attaques dans le flux boss | ADR-0007 ✅ |
| TR-boss-004 | BossAttack et BossPhase (ressources) cohérentes avec EnemyAttack et AttackRunner | ⚠️ Partiel (ADR-0003) — précisé au niveau des stories |

## Untraced Requirements

- TR-boss-004 : couverture partielle, détail fixé par la story 001

## Stories

| # | Story | Type | Status | CA du GDD |
|---|-------|------|--------|-----------|
| 001 | [Sélection des attaques et télégraphes](story-001-selection-et-telegraphes.md) | Logic | Complete | CA-03, CA-04, CA-13 (logique) |
| 002 | [Phases par seuils de PV](story-002-phases.md) | Logic | Complete | CA-05 |
| 003 | [Jauge de déséquilibre et renvoi de l'orbe géant](story-003-desequilibre.md) | Logic | Complete | CA-06, CA-07 |
| 004 | [Tirage des boss, entrée en scène, coop et rage](story-004-calendrier-coop-rage.md) | Logic | Complete | CA-01, CA-11, CA-12 |
| 005 | [Combat de boss dans l'arène](story-005-combat-dans-l-arene.md) | Integration | Complete | CA-02, CA-08, CA-09, CA-10 |
| 006 | [Barre de boss](story-006-barre-de-boss.md) | UI | Complete | UI Requirements |

TR-boss-004 (BossAttack / BossPhase cohérentes avec EnemyAttack) : tranché par la story 001 — objets purs
`BossAttackSelector` et `BossPhases` lisant les attaques dans `assets/data/bosses.json`, plutôt que des ressources `.tres`
(ADR-0001 : données JSON).

## Definition of Done

- Every story implemented, reviewed and closed with `/story-done`
- Every acceptance criterion of design/gdd/boss-scriptes.md verified
- Logic and Integration stories have passing tests in the test root
- Visual/Feel and UI stories have retained screenshots in `production/qa/evidence/`
  (a lead sign-off too for Visual/Feel)
