# Epic: Écran d'amélioration

> **Layer**: Presentation
> **GDD**: design/gdd/ecran-d-amelioration.md
> **Architecture Module**: Écran d'amélioration (UI)
> **Status**: In Progress
> **Stories**: 4 (voir ci-dessous)

## Overview

C'est la vitrine du système Objets & raretés : il affiche l'offre, envoie le choix ou la relance au serveur, gère la file des offres en attente et présente les Uniques (objets générés) de façon spéciale. Le moment doit être rapide (2 – 5 s en moyenne) mais permettre de comprendre un objet nouveau.

## Governing ADRs

| ADR | Decision Summary | Engine Risk |
|-----|------------------|-------------|
| ADR-0006: Simulation à tick fixe 60 Hz avec serveur qui fait autorité | simulation de gameplay à tick fixe 60 Hz (`_physics_process`), un serveur (local en solo) qui détient l'état et le hasard, des clients qui envoient leurs entrées, prédisent leur héros et… | HIGH |
| ADR-0011: Cycle de vie de la partie : MatchServer, phases, pause solo et fin de partie | `MatchServer` est l'unique machine d'états de la partie (mode, phases, horloge en ticks, réapparitions, victoire, défaite) ; `MatchContext` n'en est que la vue ; la pause n'existe qu'en solo et… | LOW |

## GDD Requirements

| TR-ID | Requirement | ADR Coverage |
|-------|-------------|--------------|
| TR-amelioration-001 | Choix et relance envoyés comme requêtes serveur ; confirmation attendue (≤ 100 ms visée) | ADR-0006 ✅ |
| TR-amelioration-002 | Pause à l'ouverture en solo ; offre en attente sans pause en multijoueur | ADR-0011 ✅ |

## Stories

| # | Story | Type | Status |
|---|---|---|---|
| 001 | [Modèle pur de l'écran](story-001-modele-de-l-ecran.md) | Logic | Complete |
| 002 | [Demandes au serveur, pause solo, file](story-002-demandes-serveur-et-pause.md) | Integration | Complete |
| 003 | [Cartes : Uniques, étiquettes, manette](story-003-cartes-uniques-et-manette.md) | UI | Complete |
| 004 | [Offres en attente (multijoueur)](story-004-offres-en-attente.md) | Integration | Ready |

## Definition of Done

- Every story implemented, reviewed and closed with `/story-done`
- Every acceptance criterion of design/gdd/ecran-d-amelioration.md verified
- Logic and Integration stories have passing tests in the test root
- Visual/Feel and UI stories have retained screenshots in `production/qa/evidence/`
  (a lead sign-off too for Visual/Feel)
