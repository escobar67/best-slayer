# Epic: Stats & modificateurs

> **Layer**: Core
> **GDD**: design/gdd/stats-et-modificateurs.md
> **Architecture Module**: StatBlock
> **Status**: Ready
> **Stories**: 4 stories créées — voir le tableau ci-dessous

## Overview

Stats & modificateurs est le **propriétaire unique de toutes les statistiques de combat** de Best Slayer : PV max, dégâts, vitesse d'attaque, vitesse de déplacement, recharges, critique, armure, portée de ramassage, etc. Chaque combattant — héros, ennemi, boss, structure PVP — possède un **bloc de stats** ; tout ce qui veut modifier une stat (objet, niveau, mutateur, comeback, artisanat, malédiction, effet temporaire) y ajoute un **modificateur étiqueté par sa source**, et le système calcule la valeur finale.

## Governing ADRs

| ADR | Decision Summary | Engine Risk |
|-----|------------------|-------------|
| ADR-0003: Entités de combat : base commune + composants + données | une base commune légère par famille (`EnemyBase`, `BossBase` qui en hérite, `HeroBase`), des **composants** pour les pièces réutilisables (santé, attaque par phases, kit du héros) et les valeurs… | LOW |
| ADR-0006: Simulation à tick fixe 60 Hz avec serveur qui fait autorité | simulation de gameplay à tick fixe 60 Hz (`_physics_process`), un serveur (local en solo) qui détient l'état et le hasard, des clients qui envoient leurs entrées, prédisent leur héros et… | HIGH |
| ADR-0008: Stats et modificateurs : bloc de stats unique par combattant | un `StatBlock` par combattant, propriétaire unique des stats, avec un catalogue fermé, trois couches de modificateurs (plat, additif, multiplicatif) étiquetés par source, un cache recalculé à la… | LOW |

## GDD Requirements

| TR-ID | Requirement | ADR Coverage |
|-------|-------------|--------------|
| TR-stats-001 | Un bloc de stats (StatBlock) par combattant, catalogue de stats fermé | ADR-0008, ADR-0003 ✅ |
| TR-stats-002 | Modificateurs en 3 couches (plat, additif, multiplicatif) avec source, durée, plafonds et planchers | ADR-0008 ✅ |
| TR-stats-003 | Recalcul à la modification (cache) ; signal stat_changed ; décomposition par source pour l'UI | ADR-0008 ✅ |
| TR-stats-004 | Le serveur tient les blocs ; les clients reçoivent les valeurs finales | ADR-0006 ✅ |

## Definition of Done

- Every story implemented, reviewed and closed with `/story-done`
- Every acceptance criterion of design/gdd/stats-et-modificateurs.md verified
- Logic and Integration stories have passing tests in the test root
- Visual/Feel and UI stories have retained screenshots in `production/qa/evidence/`
  (a lead sign-off too for Visual/Feel)

## Stories

| # | Story | Type | Estimate | Status |
|---|-------|------|----------|--------|
| 001 | [StatBlock : couches, ordre, retrait et expiration](story-001-stat-block.md) | Logic | M | Complete |
| 002 | [Formules d'armure, de critique et de PV max](story-002-formules.md) | Logic | S | Complete |
| 003 | [Catalogue de stats dans les données](story-003-catalogue.md) | Config/Data | S | Complete |
| 004 | [Intégrer StatBlock dans le héros et les objets](story-004-integration-heros.md) | Integration | L | Ready |
