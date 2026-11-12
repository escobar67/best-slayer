# Epic: Menus & interface du hub

> **Layer**: Presentation
> **GDD**: design/gdd/menus-et-hub.md
> **Architecture Module**: Menus / hub (UI)
> **Status**: In Progress — reste la story 005 (traductions)
> **Stories**: 001 – 004 closes (2026-11-12) ; 005 bloquée en partie (ADR-0014 « Proposed »)

## Overview

Le système couvre toutes les interfaces hors combat : écran titre, hub, stations, pause, options, écrans de chargement et de fin, confirmations. Il lit le Profil (héros débloqués, stats, partie suspendue) et lance les parties via Gestion de partie (mode, héros, graine). Les PNJ sarcastiques du hub (29) arrivent en Vertical Slice.

## Governing ADRs

| ADR | Decision Summary | Engine Risk |
|-----|------------------|-------------|
| ADR-0009: Sauvegarde : profil, options et suspension en fichiers séparés à écriture atomique | trois fichiers séparés dans `user://` (`profile.json`, `settings.cfg`, `suspend.json`), écriture atomique avec trois sauvegardes de secours, migrations de schéma en chaîne, marqueur de partie en… | LOW |
| ADR-0010: Entrées : actions de la carte d'entrées, remappage et manette partielle | toutes les actions de jeu sont des actions nommées de la carte d'entrées Godot, lues uniquement par un composant d'entrée local qui produit un paquet d'entrées horodaté par tick, envoyé au serveur… | MEDIUM |
| ADR-0012: Budget de performance : 60 fps, 16,6 ms par image et plafonds de contenu | un budget par image réparti entre simulation, IA, physique, rendu, interface et audio, des plafonds de contenu (60 ennemis, 48 voix, 2 000 appels de dessin) et des mesures obligatoires avant… | MEDIUM |

## GDD Requirements

| TR-ID | Requirement | ADR Coverage |
|-------|-------------|--------------|
| TR-menus-001 | Remappage des touches et options accessibles partout, enregistrés dans les options | ADR-0010 ✅ |
| TR-menus-002 | Tous les textes dans des fichiers de traduction (aucune chaîne en dur) | ❌ No ADR — ADR requis avant les stories concernées |
| TR-menus-003 | Écran titre → première vague en moins de 20 s ; chargement < 5 s | ⚠️ Partiel (ADR-0012) — précisé au niveau des stories |

## Untraced Requirements

- TR-menus-002 : aucun ADR (voir `architecture.md`, Required ADRs)
- TR-menus-003 : couverture partielle, détail à fixer dans une story

## Definition of Done

- Every story implemented, reviewed and closed with `/story-done`
- Every acceptance criterion of design/gdd/menus-et-hub.md verified
- Logic and Integration stories have passing tests in the test root
- Visual/Feel and UI stories have retained screenshots in `production/qa/evidence/`
  (a lead sign-off too for Visual/Feel)
