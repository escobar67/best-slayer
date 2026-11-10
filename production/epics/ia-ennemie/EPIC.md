# Epic: IA ennemie

> **Layer**: Feature
> **GDD**: design/gdd/ia-ennemie.md
> **Architecture Module**: EnemyBase
> **Status**: Ready
> **Stories**: 6 stories — voir le tableau ci-dessous

## Overview

Chaque ennemi suit le même squelette (base commune) : *Apparition → déplacement propre au type → Préparation → Active → Récupération*, avec *Étourdi* et *Mort* possibles à tout moment. Le type ne remplit que deux choses : comment il se place, et quelle attaque il prépare. Les attaques passent par l'interface de Combat & dégâts (phases, zone active, types de dégâts). Les valeurs sont dans `assets/data/enemies.json`. La composition et la montée en puissance par vague sont du ressort de Vagues & apparitions (11).

## Governing ADRs

| ADR | Decision Summary | Engine Risk |
|-----|------------------|-------------|
| ADR-0002: Communication par signaux et services (autoloads) | chaque système émet des **signaux** typés pour ses événements ; quelques **autoloads** (services) seulement pour l'état global (GameData, Rng, Profile, Settings, Feedback, Audio) ; interdiction de… | LOW |
| ADR-0003: Entités de combat : base commune + composants + données | une base commune légère par famille (`EnemyBase`, `BossBase` qui en hérite, `HeroBase`), des **composants** pour les pièces réutilisables (santé, attaque par phases, kit du héros) et les valeurs… | LOW |
| ADR-0004: Détection des coups : zones actives balayées par la physique | détection par **requêtes de forme** de la physique (`PhysicsShapeQueryParameters3D` / `ShapeCast3D`) sur des calques dédiés, exécutées à chaque tick de physique pendant la phase active, avec un… | MEDIUM |
| ADR-0006: Simulation à tick fixe 60 Hz avec serveur qui fait autorité | simulation de gameplay à tick fixe 60 Hz (`_physics_process`), un serveur (local en solo) qui détient l'état et le hasard, des clients qui envoient leurs entrées, prédisent leur héros et… | HIGH |
| ADR-0007: Hasard à graine : flux nommés dérivés par SHA-256 | une graine maître par partie, des flux nommés (`arena`, `waves`, `spawns`, `enemy_ai`, `boss`, `loot:<slot>`…) dont la graine est dérivée par SHA-256, chacun avec son propre… | MEDIUM |
| ADR-0012: Budget de performance : 60 fps, 16,6 ms par image et plafonds de contenu | un budget par image réparti entre simulation, IA, physique, rendu, interface et audio, des plafonds de contenu (60 ennemis, 48 voix, 2 000 appels de dessin) et des mesures obligatoires avant… | MEDIUM |

## GDD Requirements

| TR-ID | Requirement | ADR Coverage |
|-------|-------------|--------------|
| TR-ia-001 | EnemyBase commune ; attaques décrites par EnemyAttack et jouées par un AttackRunner | ADR-0003 ✅ |
| TR-ia-002 | Zone active balayée, un coup par cible, le dash traverse | ADR-0004 ✅ |
| TR-ia-003 | IA exécutée uniquement sur le serveur ; décision à 20 Hz (tous les 3 ticks) | ⚠️ Partiel (ADR-0006) — précisé au niveau des stories |
| TR-ia-004 | Variations de comportement tirées dans le flux enemy_ai | ADR-0007 ✅ |
| TR-ia-005 | Cible choisie par menace parmi les héros vivants (N joueurs, sans groupe global) | ADR-0002 ✅ |
| TR-ia-006 | Budget de performance : au plus 60 ennemis vivants dans le budget d'une image | ADR-0012 ✅ |

## Untraced Requirements

- TR-ia-003 : couverture partielle, détail à fixer dans une story

## Stories

| # | Story | Type | Status | ADR |
|---|-------|------|--------|-----|
| 001 | [Squelette commun (phases, autorité, rythme de pensée)](story-001-squelette-commun.md) | Logic | Complete | ADR-0003, ADR-0006 |
| 002 | [Télégraphes à graine et interruption](story-002-telegraphes-et-interruption.md) | Logic | Complete | ADR-0007, ADR-0001 |
| 003 | [Ciblage par menace et absence de cible](story-003-ciblage-par-menace.md) | Logic | Complete | ADR-0002 |
| 004 | [Les 4 types du MVP et leurs contres](story-004-quatre-types-et-contres.md) | Integration | Complete | ADR-0003, ADR-0004 |
| 005 | [Élites et affixes](story-005-elites-et-affixes.md) | Logic | Complete | ADR-0003, ADR-0007, ADR-0008 |
| 006 | [Séparation, déterminisme et performance](story-006-separation-determinisme-perf.md) | Integration | Complete | ADR-0007, ADR-0012 |

Couverture des critères du GDD : CA-01, CA-03 (002) · CA-04, CA-05 (003) · CA-02, CA-06 à CA-09 (004) · CA-10, CA-11
(005) · CA-12 à CA-14 (006) · TR-ia-003 (décision à 20 Hz, serveur seul) précisé par la story 001.

## Definition of Done

- Every story implemented, reviewed and closed with `/story-done`
- Every acceptance criterion of design/gdd/ia-ennemie.md verified
- Logic and Integration stories have passing tests in the test root
- Visual/Feel and UI stories have retained screenshots in `production/qa/evidence/`
  (a lead sign-off too for Visual/Feel)
