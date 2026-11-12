# Epic: Monnaies & matériaux

> **Layer**: Feature
> **GDD**: design/gdd/monnaies-et-materiaux.md
> **Architecture Module**: Économie de partie (`src/gameplay/economy/`, `MatchServer`)
> **Status**: Complete
> **Stories**: 4 (voir ci-dessous)

## Overview

Six ressources de partie (Or, Ferrite d'Écho, Cendre d'Étoile Morte, Sève de Néon, Os de Rouille, Poussière de Faille) décrites dans `assets/data/currencies.json`. Un `Wallet` pur par héros, détenu par le `MatchServer`, remplace les compteurs en dur du prototype de forge (`RunForge` l'utilise comme porte-monnaie). Les drops sont tirés à la graine (flux `drops:<slot>`), tombent au sol et ne sont crédités qu'au ramassage. Le HUD affiche toutes les ressources détenues ; le profil garde « Or gagné ».

API serveur pour les systèmes Artisanat (19) et Événements (15) : `MatchServer.wallet(slot)`, `request_spend(slot, costs)`, `grant(slot, gains)`.

## Governing ADRs

| ADR | Decision Summary | Engine Risk |
|-----|------------------|-------------|
| ADR-0001: Données d'équilibrage en JSON versionné | `currencies.json` déclaré au manifeste | LOW |
| ADR-0006: Autorité serveur | toute transaction passe par `MatchServer` | LOW |
| ADR-0007: Hasard à graine | nouveau flux par joueur `drops:<slot>` | LOW |

## Décisions prises sans Juan David (GDD en Draft)

- Flux `drops:<slot>` distinct de `loot:<slot>` : tirer les drops dans `loot` aurait décalé les offres d'objets à chaque ennemi tué.
- Ferrite sur ennemi normal : probabilité 0,042 (F2) au lieu du compteur fixe « 1 tous les 24 kills » du prototype (`sources.normal.chances.ferrite`).
- Dotation de départ 40 or + 1 ferrite (prototype), en données (`start`).
- Noms actuels gardés ; butin individuel par joueur, matériaux rares compris ; pas de vente d'objets ; table `chest` en données seulement (aucun coffre n'apparaît tant que l'Arène procédurale ne les pilote pas).
- Élite : 1 ferrite garantie (comme le prototype) + 1 matériau selon l'affixe (`sources.elite.by_affix` : Rapide et Instable → Sève, Blindé et Incendiaire → Cendre).
- Boss : 60 or, 2 ferrite, 1 os (prototype) + 1 Poussière de Faille garantie, Cendre et Sève à 50 %.
- La prime de fin de vague du mode tranche reste créditée directement (pas de butin au sol).
- Hors périmètre : délai de 60 s du portefeuille d'un joueur déconnecté (réseau), coûts de forge (restent dans `run_forge.gd`).

## Stories

| # | Story | Type | Status |
|---|---|---|---|
| 001 | [Données et Wallet](story-001-donnees-et-wallet.md) | Logic | Complete |
| 002 | [Drops à la graine et autorité serveur](story-002-drops-et-autorite-serveur.md) | Integration | Complete |
| 003 | [Butin au sol et ramassage](story-003-butin-au-sol.md) | Visual/Feel | Complete |
| 004 | [Compteurs du HUD, fiche Tab et profil](story-004-hud-et-profil.md) | UI | Complete |
