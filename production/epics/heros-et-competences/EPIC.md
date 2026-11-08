# Epic: Héros & compétences

> **Layer**: Feature
> **GDD**: design/gdd/heros-et-competences.md
> **Architecture Module**: HeroBase + composants de kit
> **Status**: Ready
> **Stories**: Not yet created — run `/create-stories heros-et-competences`

## Overview

Ce système définit le cadre commun des héros (rôles, bandes de stats, règle d'équilibre, structure du kit, jauge d'ultime, données) et le contenu du héros 1. Les mouvements viennent du Contrôleur (3), les dégâts passent par Combat (5), les stats par Stats & modificateurs (4). Les objets peuvent modifier chaque pièce du kit (ex. Boomerang Jumeau). Données : `assets/data/heroes/<id>.json`.

## Governing ADRs

| ADR | Decision Summary | Engine Risk |
|-----|------------------|-------------|
| ADR-0003: Entités de combat : base commune + composants + données | une base commune légère par famille (`EnemyBase`, `BossBase` qui en hérite, `HeroBase`), des **composants** pour les pièces réutilisables (santé, attaque par phases, kit du héros) et les valeurs… | LOW |
| ADR-0004: Détection des coups : zones actives balayées par la physique | détection par **requêtes de forme** de la physique (`PhysicsShapeQueryParameters3D` / `ShapeCast3D`) sur des calques dédiés, exécutées à chaque tick de physique pendant la phase active, avec un… | MEDIUM |
| ADR-0006: Simulation à tick fixe 60 Hz avec serveur qui fait autorité | simulation de gameplay à tick fixe 60 Hz (`_physics_process`), un serveur (local en solo) qui détient l'état et le hasard, des clients qui envoient leurs entrées, prédisent leur héros et… | HIGH |

## GDD Requirements

| TR-ID | Requirement | ADR Coverage |
|-------|-------------|--------------|
| TR-heros-001 | HeroBase = contrôleur + composants de kit (attaque, compétence, ultime, passif) configurés par heroes/<id>.json | ADR-0003 ✅ |
| TR-heros-002 | Le serveur valide lancers, recharges et jauge ; le client prédit animation et son | ADR-0006 ✅ |
| TR-heros-003 | La Lame touche à l'aller et au retour (registre de touches remis à zéro) | ADR-0004 ✅ |
| TR-heros-004 | Les objets peuvent modifier une pièce du kit sans modifier le héros | ⚠️ Partiel (ADR-0003) — précisé au niveau des stories |

## Untraced Requirements

- TR-heros-004 : couverture partielle, détail à fixer dans une story

## Definition of Done

- Every story implemented, reviewed and closed with `/story-done`
- Every acceptance criterion of design/gdd/heros-et-competences.md verified
- Logic and Integration stories have passing tests in the test root
- Visual/Feel and UI stories have retained screenshots in `production/qa/evidence/`
  (a lead sign-off too for Visual/Feel)
