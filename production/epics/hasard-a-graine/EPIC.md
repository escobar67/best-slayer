# Epic: Hasard à graine (RNG)

> **Layer**: Foundation
> **GDD**: design/gdd/hasard-a-graine.md
> **Architecture Module**: Rng (autoload)
> **Status**: Ready
> **Stories**: 4 stories créées — voir le tableau ci-dessous

## Overview

Le Hasard à graine est la **source unique de tout l'aléatoire de gameplay** de Best Slayer : forme de l'arène, composition et position des vagues, comportements ennemis, boss, mutateurs, événements, objets proposés, coups critiques. Chaque partie part d'une **graine maître** ; de cette graine naissent des **flux indépendants**, un par système (et un par joueur pour le butin). Le joueur ne voit pas ce système, mais il en vit les effets : chaque partie est différente, et pourtant une même graine partagée entre amis reproduit **le même monde et les mêmes objets proposés** à choix identiques.

## Governing ADRs

| ADR | Decision Summary | Engine Risk |
|-----|------------------|-------------|
| ADR-0006: Simulation à tick fixe 60 Hz avec serveur qui fait autorité | simulation de gameplay à tick fixe 60 Hz (`_physics_process`), un serveur (local en solo) qui détient l'état et le hasard, des clients qui envoient leurs entrées, prédisent leur héros et… | HIGH |
| ADR-0007: Hasard à graine : flux nommés dérivés par SHA-256 | une graine maître par partie, des flux nommés (`arena`, `waves`, `spawns`, `enemy_ai`, `boss`, `loot:<slot>`…) dont la graine est dérivée par SHA-256, chacun avec son propre… | MEDIUM |

## GDD Requirements

| TR-ID | Requirement | ADR Coverage |
|-------|-------------|--------------|
| TR-hasard-001 | Graine maître 64 bits par partie ; flux nommés dérivés par SHA-256 (nom, emplacement) | ADR-0007 ✅ |
| TR-hasard-002 | Aucun hasard global dans le code de gameplay (lint) ; hasard cosmétique séparé et non semé | ADR-0007 ✅ |
| TR-hasard-003 | Le serveur détient seul les flux de gameplay ; les clients reçoivent les résultats | ADR-0007, ADR-0006 ✅ |
| TR-hasard-004 | État de chaque flux sauvegardable et restaurable (suspension, replays) | ADR-0007 ✅ |
| TR-hasard-005 | Code de seed partageable lisible (génération et lecture) | ⚠️ Partiel (—) — précisé au niveau des stories |

## Untraced Requirements

- TR-hasard-005 : couverture partielle, détail à fixer dans une story

## Definition of Done

- Every story implemented, reviewed and closed with `/story-done`
- Every acceptance criterion of design/gdd/hasard-a-graine.md verified
- Logic and Integration stories have passing tests in the test root
- Visual/Feel and UI stories have retained screenshots in `production/qa/evidence/`
  (a lead sign-off too for Visual/Feel)

## Stories

| # | Story | Type | Estimate | Status |
|---|-------|------|----------|--------|
| 001 | [Dérivation des flux (F1) et registre des noms](story-001-derivation-et-registre.md) | Logic | M | Complete |
| 002 | [Flux de hasard : tirages, pondération et état](story-002-flux-et-tirages.md) | Logic | M | Complete |
| 003 | [Code de seed partageable](story-003-code-de-seed.md) | Logic | S | Complete |
| 004 | [Lint RNG et hasard cosmétique](story-004-lint-rng.md) | Logic | S | In Review |
