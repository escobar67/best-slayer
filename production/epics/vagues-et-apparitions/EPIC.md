# Epic: Vagues & apparitions

> **Layer**: Feature
> **GDD**: design/gdd/vagues-et-apparitions.md
> **Architecture Module**: WaveDirector + SpawnPlacer
> **Status**: Ready
> **Stories**: 6 stories créées — voir le tableau ci-dessous

## Overview

Le système suit le déroulé fixé par Gestion de partie (vagues de 65 s au plus, pause de 6 s, boss à 10 et 20 min, boss final après la vague 20). Au début de chaque vague, il tire la composition dans le flux `waves` ; pendant la vague, il fait apparaître les ennemis par petits groupes, en respectant un plafond d'ennemis vivants, et tire leur position dans le flux `spawns`. Il applique la montée des PV par vague et choisit les Élites et leurs affixes. Les valeurs sont dans `assets/data/arena_waves.json`.

## Governing ADRs

| ADR | Decision Summary | Engine Risk |
|-----|------------------|-------------|
| ADR-0007: Hasard à graine : flux nommés dérivés par SHA-256 | une graine maître par partie, des flux nommés (`arena`, `waves`, `spawns`, `enemy_ai`, `boss`, `loot:<slot>`…) dont la graine est dérivée par SHA-256, chacun avec son propre… | MEDIUM |
| ADR-0011: Cycle de vie de la partie : MatchServer, phases, pause solo et fin de partie | `MatchServer` est l'unique machine d'états de la partie (mode, phases, horloge en ticks, réapparitions, victoire, défaite) ; `MatchContext` n'en est que la vue ; la pause n'existe qu'en solo et… | LOW |
| ADR-0012: Budget de performance : 60 fps, 16,6 ms par image et plafonds de contenu | un budget par image réparti entre simulation, IA, physique, rendu, interface et audio, des plafonds de contenu (60 ennemis, 48 voix, 2 000 appels de dessin) et des mesures obligatoires avant… | MEDIUM |

## GDD Requirements

| TR-ID | Requirement | ADR Coverage |
|-------|-------------|--------------|
| TR-vagues-001 | WaveDirector : composition par budget de points, tirages dans waves et spawns | ADR-0007 ✅ |
| TR-vagues-002 | Positionnement des apparitions en anneau sur sol libre (requêtes physiques) | ⚠️ Partiel (—) — précisé au niveau des stories |
| TR-vagues-003 | Plafond global de 60 ennemis vivants quel que soit le nombre de joueurs | ADR-0012 ✅ |

## Untraced Requirements

- TR-vagues-002 : couverture partielle, détail à fixer dans une story

## Stories

| # | Story | Type | Estimate | Status |
|---|-------|------|----------|--------|
| 001 | [Composition par budget de points](story-001-composition-par-budget.md) | Logic | 4h | Complete |
| 002 | [Élites, affixes et montée des PV](story-002-elites-et-pv.md) | Logic | 3h | Complete |
| 003 | [Tirage du type de vague](story-003-vagues-speciales.md) | Logic | 3h | Complete |
| 004 | [Plafond d'ennemis vivants et coop](story-004-plafond-et-coop.md) | Logic | 2h | Complete |
| 005 | [Points d'apparition en anneau et groupes](story-005-anneau-d-apparition.md) | Integration | 4h | Complete |
| 006 | [Déroulé de vague : annonces, fin, boss, déterminisme](story-006-deroule-de-vague.md) | Integration | 5h | Complete |

CA-14 (XP cumulée à ±15 % de `X(t)`) est déjà couvert par `tests/balance/xp_pacing_test.gd`, qui compose les vagues avec le
vrai directeur ; aucune story dédiée. Bannières et couleurs des cercles : capture en jeu (hors de ces stories).

## Definition of Done

- Every story implemented, reviewed and closed with `/story-done`
- Every acceptance criterion of design/gdd/vagues-et-apparitions.md verified
- Logic and Integration stories have passing tests in the test root
- Visual/Feel and UI stories have retained screenshots in `production/qa/evidence/`
  (a lead sign-off too for Visual/Feel)
