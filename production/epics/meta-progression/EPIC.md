# Epic: Méta-progression

> **Layer**: Feature
> **GDD**: design/gdd/meta-progression.md
> **Architecture Module**: MetaModel (logique pure) + ProfileService (stockage)
> **Status**: In Progress
> **Stories**: 4 (voir ci-dessous)

## Overview

La progression entre les parties ne donne **jamais de puissance** : des points de maîtrise (PM) gagnés par des objectifs de skill font monter un rang ; des défis uniques ou le rang débloquent des héros et des titres. Valeurs dans `assets/data/meta.json`, logique dans `src/core/meta_model.gd`, stockage dans le profil (schéma v3).

## Governing ADRs

| ADR | Decision Summary | Engine Risk |
|-----|------------------|-------------|
| ADR-0001: Données d'équilibrage en JSON versionné | `meta.json` déclaré dans le manifeste, validé par `GameData`. | LOW |
| ADR-0008: Stats et modificateurs | La source `meta:` est refusée par le StatBlock : aucun déblocage ne porte de modificateur. | LOW |
| ADR-0009: Sauvegarde, profil, suspension | Schéma versionné, migrations en chaîne, somme de contrôle. | LOW |

## Stories

| # | Story | Type | Status |
|---|---|---|---|
| 001 | [Données, PM et rang](story-001-donnees-pm-et-rang.md) | Logic | Complete |
| 002 | [Objectifs, rotation, déblocages et contrat](story-002-objectifs-rotation-deblocages.md) | Logic | Not Started |
| 003 | [Profil v3 et enregistrement de fin de partie](story-003-profil-v3-et-fin-de-partie.md) | Integration | Not Started |
| 004 | [Écran de fin, hub et Vestiaire](story-004-ecran-de-fin-hub-vestiaire.md) | UI | Not Started |

## Definition of Done

- Chaque critère d'acceptation du GDD (CA-01 à CA-05) est couvert par un test
- Les stories Logic et Integration ont des tests verts ; la story UI a des captures dans `production/qa/evidence/`
