# Epic: Objets & raretés

> **Layer**: Core
> **GDD**: design/gdd/objets-et-raretes.md
> **Architecture Module**: OfferService + Inventory + ItemEffect
> **Status**: Ready
> **Stories**: 4 stories créées — voir le tableau ci-dessous

## Overview

Objets & raretés gère **ce que le joueur gagne pendant une partie** : un catalogue d'objets répartis en six raretés (commun, rare, super rare, épique, légendaire, unique), le **tirage des offres** à chaque montée de niveau (trois objets au choix, relances limitées), les **objets Uniques** générés pour la partie, l'**inventaire** (illimité, avec empilement borné par objet) et l'application de chaque objet : des **modificateurs de stats** (via Stats & modificateurs) et des **effets spéciaux** qui réagissent aux événements de combat.

## Governing ADRs

| ADR | Decision Summary | Engine Risk |
|-----|------------------|-------------|
| ADR-0001: Données d'équilibrage en JSON versionné | fichiers JSON dans `assets/data/` avec `schema_version`, un manifeste `data_manifest.json` portant `data_version` et un `content_hash`, chargés par un service unique `GameData` en lecture seule. | MEDIUM |
| ADR-0002: Communication par signaux et services (autoloads) | chaque système émet des **signaux** typés pour ses événements ; quelques **autoloads** (services) seulement pour l'état global (GameData, Rng, Profile, Settings, Feedback, Audio) ; interdiction de… | LOW |
| ADR-0006: Simulation à tick fixe 60 Hz avec serveur qui fait autorité | simulation de gameplay à tick fixe 60 Hz (`_physics_process`), un serveur (local en solo) qui détient l'état et le hasard, des clients qui envoient leurs entrées, prédisent leur héros et… | HIGH |
| ADR-0007: Hasard à graine : flux nommés dérivés par SHA-256 | une graine maître par partie, des flux nommés (`arena`, `waves`, `spawns`, `enemy_ai`, `boss`, `loot:<slot>`…) dont la graine est dérivée par SHA-256, chacun avec son propre… | MEDIUM |

## GDD Requirements

| TR-ID | Requirement | ADR Coverage |
|-------|-------------|--------------|
| TR-objets-001 | Catalogue d'objets et six raretés en données JSON | ADR-0001 ✅ |
| TR-objets-002 | Offres tirées dans loot:<slot> ; relances dans loot_reroll:<slot> ; Uniques dans uniques:<slot> | ADR-0007 ✅ |
| TR-objets-003 | Effets spéciaux abonnés aux événements de combat (ItemEffect), cycle de vie défini | ⚠️ Partiel (ADR-0002) — précisé au niveau des stories |
| TR-objets-004 | Le serveur tire les offres, valide le choix et applique l'objet | ADR-0006 ✅ |
| TR-objets-005 | Offres en attente en multijoueur (tirées à l'ouverture, état répliqué) | ⚠️ Partiel (ADR-0006) — précisé au niveau des stories |

## Untraced Requirements

- TR-objets-003 : couverture partielle, détail à fixer dans une story
- TR-objets-005 : couverture partielle, détail à fixer dans une story

## Definition of Done

- Every story implemented, reviewed and closed with `/story-done`
- Every acceptance criterion of design/gdd/objets-et-raretes.md verified
- Logic and Integration stories have passing tests in the test root
- Visual/Feel and UI stories have retained screenshots in `production/qa/evidence/`
  (a lead sign-off too for Visual/Feel)

## Stories

| # | Story | Type | Estimate | Status |
|---|-------|------|----------|--------|
| 001 | [Offres d'objets et Chance (calcul pur)](story-001-offres-et-chance.md) | Logic | 4h | Complete |
| 002 | [Relances de l'offre (3 par partie)](story-002-relances.md) | Logic | 3h | Complete |
| 003 | [Budget de puissance et générateur d'Uniques](story-003-budget-et-unique.md) | Logic | 5h | Complete |
| 004 | [Brancher les offres dans l'écran de montée de niveau](story-004-integration-ui.md) | Integration | 4h | Ready |
