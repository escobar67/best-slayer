# Epic: HUD de combat

> **Layer**: Presentation
> **GDD**: design/gdd/hud-de-combat.md
> **Architecture Module**: CombatHUD
> **Status**: Done (2026-11-12) — stories 001 à 007 closes
> **Stories**: 7 stories (story-001 à story-007), créées le 2026-11-11

## Overview

Le HUD est une couche d'interface (CanvasLayer) qui écoute les signaux du héros local, des Vagues, des Boss, de Gestion de partie et des Objets. Il n'a aucune logique de jeu : il affiche. En coop, il ajoute les portraits des alliés. Il partage le budget de lisibilité du Feedback : rien d'opaque au centre de l'écran.

## Governing ADRs

| ADR | Decision Summary | Engine Risk |
|-----|------------------|-------------|
| ADR-0002: Communication par signaux et services (autoloads) | chaque système émet des **signaux** typés pour ses événements ; quelques **autoloads** (services) seulement pour l'état global (GameData, Rng, Profile, Settings, Feedback, Audio) ; interdiction de… | LOW |

## GDD Requirements

| TR-ID | Requirement | ADR Coverage |
|-------|-------------|--------------|
| TR-hud-001 | HUD abonné aux signaux du héros local, sans lecture directe d'état | ADR-0002 ✅ |
| TR-hud-002 | Mise à l'échelle et options d'affichage (taille 75–125 %, opacité) | ❌ No ADR — ADR requis avant les stories concernées |

## Untraced Requirements

- TR-hud-002 : aucun ADR (voir `architecture.md`, Required ADRs)

## Definition of Done

- Every story implemented, reviewed and closed with `/story-done`
- Every acceptance criterion of design/gdd/hud-de-combat.md verified
- Logic and Integration stories have passing tests in the test root
- Visual/Feel and UI stories have retained screenshots in `production/qa/evidence/`
  (a lead sign-off too for Visual/Feel)
