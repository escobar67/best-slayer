# Epic: Gestion de partie

> **Layer**: Core
> **GDD**: design/gdd/gestion-de-partie.md
> **Architecture Module**: MatchServer + MatchContext
> **Status**: Ready
> **Stories**: 3 stories créées — voir le tableau ci-dessous

## Overview

Gestion de partie est **l'arbitre d'une partie** : il la crée (mode, joueurs, équipes, graine, version des données), la fait avancer de phase en phase, gère **la mort et la réapparition** des héros selon le mode, décide de la **victoire** ou de la **défaite**, puis clôt la partie (écran de fin, statistiques, retour au hub). Un mode est une combinaison de règles déclarée dans les données : au MVP, le mode **Arène – Solo** ; ensuite **Arène – Coop** et **PVP par équipes**. Le joueur ressent ce système comme le cadre de chaque partie : une tension qui monte, une mort qui coûte sans tout effacer, et une fin claire. Rien de puissant ne persiste après la partie.

## Governing ADRs

| ADR | Decision Summary | Engine Risk |
|-----|------------------|-------------|
| ADR-0006: Simulation à tick fixe 60 Hz avec serveur qui fait autorité | simulation de gameplay à tick fixe 60 Hz (`_physics_process`), un serveur (local en solo) qui détient l'état et le hasard, des clients qui envoient leurs entrées, prédisent leur héros et… | HIGH |
| ADR-0011: Cycle de vie de la partie : MatchServer, phases, pause solo et fin de partie | `MatchServer` est l'unique machine d'états de la partie (mode, phases, horloge en ticks, réapparitions, victoire, défaite) ; `MatchContext` n'en est que la vue ; la pause n'existe qu'en solo et… | LOW |

## GDD Requirements

| TR-ID | Requirement | ADR Coverage |
|-------|-------------|--------------|
| TR-gestion-001 | Une partie = mode (données) + configuration ; phases, victoire, défaite, réapparitions selon le mode | ADR-0011 ✅ |
| TR-gestion-002 | Le serveur fait avancer les phases et décide morts, victoire et défaite (ordre du tick) | ADR-0006 ✅ |
| TR-gestion-003 | Pause : vraie pause en solo (simulation, délais, offres gelés) ; aucune pause en multijoueur | ADR-0011 ✅ |
| TR-gestion-004 | Joueur déconnecté : emplacement réservé et reconnexion possible | ADR-0006 ✅ |

## Definition of Done

- Every story implemented, reviewed and closed with `/story-done`
- Every acceptance criterion of design/gdd/gestion-de-partie.md verified
- Logic and Integration stories have passing tests in the test root
- Visual/Feel and UI stories have retained screenshots in `production/qa/evidence/`
  (a lead sign-off too for Visual/Feel)

## Stories

| # | Story | Type | Estimate | Status |
|---|-------|------|----------|--------|
| 001 | [Règles de partie pures (chrono, vies, séries, défaite, point sûr)](story-001-regles-pures.md) | Logic | 6h | Complete |
| 002 | [Machine à états de la partie (Match) et signaux](story-002-machine-a-etats.md) | Logic | 6h | Ready |
| 003 | [Brancher vies, réapparition et chrono dans le jeu](story-003-integration-wave-manager.md) | Integration | 8h | Ready |
