# Epic: Combat & dégâts

> **Layer**: Core
> **GDD**: design/gdd/combat-et-degats.md
> **Architecture Module**: Combat (autoload), AttackRunner + HitRegistry
> **Status**: Ready
> **Stories**: 5 stories créées — voir le tableau ci-dessous

## Overview

Combat & dégâts définit **comment un combattant en blesse un autre** : attaques, fenêtres de frappe, calcul des dégâts (stats, critique, types et résistances, armure), recul, étourdissement, invulnérabilités, mort, et les événements que le reste du jeu écoute (coup porté, coup reçu, kill). C'est une **interface commune** à tous — héros, ennemis, boss, structures PVP — sortie du script du héros. Le joueur le vit comme le cœur du jeu : un combo simple à trois coups qui cache une vraie maîtrise (placement dans l'arc, interruption au finisher, annulation par dash, renvoi des orbes), et chaque impact se sent (micro-pause, recul, chiffres).

## Governing ADRs

| ADR | Decision Summary | Engine Risk |
|-----|------------------|-------------|
| ADR-0002: Communication par signaux et services (autoloads) | chaque système émet des **signaux** typés pour ses événements ; quelques **autoloads** (services) seulement pour l'état global (GameData, Rng, Profile, Settings, Feedback, Audio) ; interdiction de… | LOW |
| ADR-0004: Détection des coups : zones actives balayées par la physique | détection par **requêtes de forme** de la physique (`PhysicsShapeQueryParameters3D` / `ShapeCast3D`) sur des calques dédiés, exécutées à chaque tick de physique pendant la phase active, avec un… | MEDIUM |
| ADR-0005: Feedback visuel local : arrêt sur image sans ralentir la simulation | un service `Feedback` purement visuel et local ; l'arrêt sur image fige l'affichage (animations, caméra) des nœuds concernés et non `Engine.time_scale`. | LOW |
| ADR-0006: Simulation à tick fixe 60 Hz avec serveur qui fait autorité | simulation de gameplay à tick fixe 60 Hz (`_physics_process`), un serveur (local en solo) qui détient l'état et le hasard, des clients qui envoient leurs entrées, prédisent leur héros et… | HIGH |
| ADR-0008: Stats et modificateurs : bloc de stats unique par combattant | un `StatBlock` par combattant, propriétaire unique des stats, avec un catalogue fermé, trois couches de modificateurs (plat, additif, multiplicatif) étiquetés par source, un cache recalculé à la… | LOW |

## GDD Requirements

| TR-ID | Requirement | ADR Coverage |
|-------|-------------|--------------|
| TR-combat-001 | Interface de dégâts unique (DamagePacket, Combat.apply, Hurtbox par combattant) avec ordre de résolution fixe | ADR-0004 ✅ |
| TR-combat-002 | Types de dégâts et résistances ; valeurs figées au début de l'attaque | ⚠️ Partiel (ADR-0004, ADR-0008) — précisé au niveau des stories |
| TR-combat-003 | Phases d'attaque en ticks (préparation, active, récupération), zone balayée, une touche par cible | ADR-0004 ✅ |
| TR-combat-004 | Événements de combat (hit_landed, damage_taken, killed…) écoutés par plusieurs systèmes | ADR-0002 ✅ |
| TR-combat-005 | Le serveur résout zones et dégâts ; les clients jouent localement ; historique de 16 ticks (PVP) | ⚠️ Partiel (ADR-0006) — précisé au niveau des stories |
| TR-combat-006 | Micro-pause d'impact visuelle et locale, chevauchements prolongés, plafond glissant | ADR-0005 ✅ |

## Untraced Requirements

- TR-combat-002 : couverture partielle, détail à fixer dans une story
- TR-combat-005 : couverture partielle, détail à fixer dans une story

## Definition of Done

- Every story implemented, reviewed and closed with `/story-done`
- Every acceptance criterion of design/gdd/combat-et-degats.md verified
- Logic and Integration stories have passing tests in the test root
- Visual/Feel and UI stories have retained screenshots in `production/qa/evidence/`
  (a lead sign-off too for Visual/Feel)

## Stories

| # | Story | Type | Estimate | Status |
|---|-------|------|----------|--------|
| 001 | [Calculs purs du combat (F1 à F9)](story-001-calculs-purs.md) | Logic | M | Complete |
| 002 | [DamagePacket, Hurtbox et Combat.apply](story-002-damage-packet-et-apply.md) | Integration | L | Ready |
| 003 | [AttackRunner : phases, zone balayée, une touche par cible](story-003-attack-runner.md) | Integration | L | Ready |
| 004 | [Signaux de combat (hit_landed, damage_taken, killed…)](story-004-signaux-de-combat.md) | Integration | M | Ready |
| 005 | [Recul, étourdissement et invulnérabilité du héros](story-005-recul-etourdissement.md) | Integration | M | Ready |
