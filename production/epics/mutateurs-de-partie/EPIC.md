# Epic: Mutateurs de partie

> **Layer**: Feature
> **GDD**: design/gdd/mutateurs-de-partie.md
> **Architecture Module**: Gameplay (`src/gameplay/mutators/`, crochets du `MatchServer`)
> **Status**: Complete (story 004 à valider en jeu)
> **Stories**: 5 (voir ci-dessous)

## Overview

Au début de chaque partie, le serveur tire 1 à 2 mutateurs (règles globales) dans le flux `mutators` : Gravité Lunaire, Sang Chaud, Nuit Néon, Cadence Folle, Double Boss. Un mutateur est une donnée de `assets/data/mutators.json` : modificateurs de stats (source `mutator:<id>`) et crochets nommés lus par le `MatchServer`, le directeur de vagues et l'habillage d'arène. Les mutateurs sont annoncés par un bandeau au début de la partie, listés dans la fiche Tab, sauvegardés avec la suspension et gardés dans l'historique du profil.

## Governing ADRs

| ADR | Decision Summary | Engine Risk |
|-----|------------------|-------------|
| ADR-0001: Données d'équilibrage en JSON versionné | `mutators.json` déclaré au manifeste, validé par `GameData`. | MEDIUM |
| ADR-0007: Hasard à graine | Tirage dans le flux fixe `mutators`, serveur seul. | LOW |
| ADR-0008: Stats et modificateurs | Application uniquement par `StatBlock.add_modifier`, plafonds respectés. | LOW |
| ADR-0011: Cycle de vie de la partie | Crochets de règle dans le `MatchServer`, état sauvegardé avec la suspension. | LOW |

## Stories

| # | Story | Type | Status |
|---|---|---|---|
| 001 | [Données et tirage](story-001-donnees-et-tirage.md) | Logic | Complete |
| 002 | [Application des modificateurs de stats](story-002-application-des-stats.md) | Integration | Complete |
| 003 | [Crochets Sang Chaud et Cadence Folle](story-003-crochets-sang-chaud-cadence.md) | Integration | Complete |
| 004 | [Double Boss et Nuit Néon](story-004-double-boss-et-nuit-neon.md) | Integration | In Review — à valider en jeu |
| 005 | [Bandeau, fiche Tab, suspension, historique](story-005-interface-et-suspension.md) | UI | Complete |

## Décisions de design prises en session autonome (2026-11-12)

Toutes réglables dans `assets/data/mutators.json` :

1. Mutateurs actifs dans les deux modes : `count_by_mode` = `complete` [1, 2], `tranche` [1, 1] (`[0, 0]` pour désactiver un mode).
2. Menaces : Gravité Lunaire −1, Cadence Folle 0, Sang Chaud +1, Nuit Néon +1, Double Boss +2.
3. Incompatibilité déclarée : Sang Chaud ↔ Double Boss.
4. Questions ouvertes du GDD : pas de choix par le joueur, pas de mutateur « maudit », 5 mutateurs pour la VS, PvP hors périmètre.
5. Annonce dans le hub avant le départ : reportée (la graine est tirée au lancement de la partie).

## Definition of Done

- Every story implemented, reviewed and closed
- Every acceptance criterion of design/gdd/mutateurs-de-partie.md verified
- Logic and Integration stories have passing tests in the test root
- UI stories have retained screenshots in `production/qa/evidence/`
