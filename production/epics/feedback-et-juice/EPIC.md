# Epic: Feedback & juice

> **Layer**: Presentation
> **GDD**: design/gdd/feedback-et-juice.md
> **Architecture Module**: Feedback (autoload)
> **Status**: Ready
> **Stories**: Not yet created — run `/create-stories feedback-et-juice`

## Overview

Le système écoute les événements de Combat, du Contrôleur, de l'IA, des Vagues, des Boss et des Objets, et y répond par des effets classés par **priorité** (télégraphes > coups reçus > coups portés > ambiance). Il fournit une bibliothèque d'effets réutilisables (anneau, rayon, chiffre, flash, secousse, arrêt sur image, écrasement) paramétrée par `assets/data/feedback.json`.

## Governing ADRs

| ADR | Decision Summary | Engine Risk |
|-----|------------------|-------------|
| ADR-0001: Données d'équilibrage en JSON versionné | fichiers JSON dans `assets/data/` avec `schema_version`, un manifeste `data_manifest.json` portant `data_version` et un `content_hash`, chargés par un service unique `GameData` en lecture seule. | MEDIUM |
| ADR-0002: Communication par signaux et services (autoloads) | chaque système émet des **signaux** typés pour ses événements ; quelques **autoloads** (services) seulement pour l'état global (GameData, Rng, Profile, Settings, Feedback, Audio) ; interdiction de… | LOW |
| ADR-0005: Feedback visuel local : arrêt sur image sans ralentir la simulation | un service `Feedback` purement visuel et local ; l'arrêt sur image fige l'affichage (animations, caméra) des nœuds concernés et non `Engine.time_scale`. | LOW |

## GDD Requirements

| TR-ID | Requirement | ADR Coverage |
|-------|-------------|--------------|
| TR-feedback-001 | Effets visuels et locaux uniquement ; aucune écriture dans la simulation | ADR-0005 ✅ |
| TR-feedback-002 | Arrêts sur image cumulés au plus long avec plafond glissant (valeur à unifier avec Combat F9) | ADR-0005 ✅ |
| TR-feedback-003 | Valeurs d'effets dans feedback.json | ADR-0001 ✅ |
| TR-feedback-004 | Curseurs d'accessibilité (secousse, arrêt sur image, flashs) enregistrés dans les options | ⚠️ Partiel (ADR-0002) — précisé au niveau des stories |

## Untraced Requirements

- TR-feedback-004 : couverture partielle, détail à fixer dans une story

## Definition of Done

- Every story implemented, reviewed and closed with `/story-done`
- Every acceptance criterion of design/gdd/feedback-et-juice.md verified
- Logic and Integration stories have passing tests in the test root
- Visual/Feel and UI stories have retained screenshots in `production/qa/evidence/`
  (a lead sign-off too for Visual/Feel)
