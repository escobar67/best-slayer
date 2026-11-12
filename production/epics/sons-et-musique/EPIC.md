# Epic: Sons & musique

> **Layer**: Presentation
> **GDD**: design/gdd/sons-et-musique.md
> **Architecture Module**: Audio (autoload)
> **Status**: In Progress
> **Stories**: 5 (voir ci-dessous)

## Overview

Le système fournit : des **bus** de mixage (Général, Musique, Effets, Voix, Interface), une bibliothèque d'événements sonores reliés aux mêmes déclencheurs que le Feedback, un gestionnaire de **voix** (limite de sons simultanés et priorités), et un lecteur de musique par **couches** (stems) qui se mélangent selon l'intensité. Valeurs dans `assets/data/audio.json`, fichiers dans `assets/audio/`.

## Governing ADRs

| ADR | Decision Summary | Engine Risk |
|-----|------------------|-------------|
| ADR-0001: Données d'équilibrage en JSON versionné | fichiers JSON dans `assets/data/` avec `schema_version`, un manifeste `data_manifest.json` portant `data_version` et un `content_hash`, chargés par un service unique `GameData` en lecture seule. | MEDIUM |
| ADR-0002: Communication par signaux et services (autoloads) | chaque système émet des **signaux** typés pour ses événements ; quelques **autoloads** (services) seulement pour l'état global (GameData, Rng, Profile, Settings, Feedback, Audio) ; interdiction de… | LOW |

## GDD Requirements

| TR-ID | Requirement | ADR Coverage |
|-------|-------------|--------------|
| TR-sons-001 | Autoload Audio : bus, priorités, limite de 48 voix et 4 instances par son | ⚠️ Partiel (ADR-0002) — précisé au niveau des stories |
| TR-sons-002 | Musique adaptative à 3 couches suivant l'intensité de la vague | ❌ No ADR — ADR requis avant les stories concernées |
| TR-sons-003 | Événements audio décrits dans audio.json | ADR-0001 ✅ |

## Untraced Requirements

- TR-sons-001 : couverture partielle, détail à fixer dans une story
- TR-sons-002 : aucun ADR (voir `architecture.md`, Required ADRs)

## Stories

| # | Story | Type | Status |
|---|---|---|---|
| 001 | [Bus de mixage](story-001-bus-de-mixage.md) | Integration | Complete |
| 002 | [Gestionnaire de voix](story-002-gestionnaire-de-voix.md) | Logic | Complete |
| 003 | [Événements reliés au Feedback](story-003-evenements-et-feedback.md) | Integration | Complete |
| 004 | [Musique adaptative](story-004-musique-adaptative.md) | Logic | Complete |
| 005 | [Ducking et pause](story-005-ducking-et-pause.md) | Integration | Ready |

## Definition of Done

- Every story implemented, reviewed and closed with `/story-done`
- Every acceptance criterion of design/gdd/sons-et-musique.md verified
- Logic and Integration stories have passing tests in the test root
- Visual/Feel and UI stories have retained screenshots in `production/qa/evidence/`
  (a lead sign-off too for Visual/Feel)
