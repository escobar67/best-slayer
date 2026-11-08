# Epic: Données d'équilibrage

> **Layer**: Foundation
> **GDD**: design/gdd/donnees-equilibrage.md
> **Architecture Module**: GameData (autoload)
> **Status**: Ready
> **Stories**: 3 stories créées — voir le tableau ci-dessous

## Overview

Les Données d'équilibrage sont la couche qui contient **tous les nombres qui règlent le jeu** — dégâts, PV, recharges, poids de rareté, composition des vagues, courbe d'XP — sous forme de fichiers JSON dans `assets/data/`, séparés du code. Le joueur ne voit jamais ce système directement : il en ressent l'effet à chaque coup, chaque vague et chaque tirage d'objet. Il existe pour une raison simple : un créateur solo à 5 h/semaine doit pouvoir rééquilibrer le jeu en modifiant un fichier texte, sans programmer ni risquer de casser le code, et, en multijoueur, garantir que **tous les joueurs jouent avec exactement les mêmes règles**.

## Governing ADRs

| ADR | Decision Summary | Engine Risk |
|-----|------------------|-------------|
| ADR-0001: Données d'équilibrage en JSON versionné | fichiers JSON dans `assets/data/` avec `schema_version`, un manifeste `data_manifest.json` portant `data_version` et un `content_hash`, chargés par un service unique `GameData` en lecture seule. | MEDIUM |
| ADR-0006: Simulation à tick fixe 60 Hz avec serveur qui fait autorité | simulation de gameplay à tick fixe 60 Hz (`_physics_process`), un serveur (local en solo) qui détient l'état et le hasard, des clients qui envoient leurs entrées, prédisent leur héros et… | HIGH |

## GDD Requirements

| TR-ID | Requirement | ADR Coverage |
|-------|-------------|--------------|
| TR-donnees-001 | Toute valeur d'équilibrage vit dans assets/data/ (aucun nombre de gameplay en dur dans src/) | ADR-0001 ✅ |
| TR-donnees-002 | Chaque fichier déclare schema_version ; un manifeste porte data_version et content_hash | ADR-0001 ✅ |
| TR-donnees-003 | Chargement unique au démarrage avec validation ; état Prêt/Dégradé ; erreurs jamais silencieuses | ADR-0001 ✅ |
| TR-donnees-004 | Données en lecture seule ; connexion refusée si data_version ou content_hash diffèrent | ADR-0001, ADR-0006 ✅ |
| TR-donnees-005 | Le preset d'export inclut le filtre *.json | ADR-0001 ✅ |

## Definition of Done

- Every story implemented, reviewed and closed with `/story-done`
- Every acceptance criterion of design/gdd/donnees-equilibrage.md verified
- Logic and Integration stories have passing tests in the test root
- Visual/Feel and UI stories have retained screenshots in `production/qa/evidence/`
  (a lead sign-off too for Visual/Feel)

## Stories

| # | Story | Type | Estimate | Status |
|---|-------|------|----------|--------|
| 001 | [Chargeur GameData : manifeste, schémas et validation](story-001-chargeur-et-validation.md) | Logic | M | Complete |
| 002 | [Empreinte de contenu et données en lecture seule](story-002-hash-et-lecture-seule.md) | Logic | S | Complete |
| 003 | [Compatibilité des versions et export des données](story-003-compatibilite-et-export.md) | Config/Data | S | In Review |
