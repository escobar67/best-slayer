# ADR-0004: Détection des coups : zones actives balayées par la physique

## Status

Accepted

> **Who may move this to `Accepted`: the user, or `technical-director` on the
> user's explicit confirmation. No other agent, and no skill on its own.**

## Date

2026-11-08

## Last Verified

2026-11-08

## Decision Makers

Juan David (auteur) + Claude (rétro-documentation, mode lean)

## Summary

Le combat exige qu'une attaque touche pendant sa phase active, une seule fois par cible, avec un balayage le long de la trajectoire (bond, lame). Décision : détection par **requêtes de forme** de la physique (`PhysicsShapeQueryParameters3D` / `ShapeCast3D`) sur des calques dédiés, exécutées à chaque tick de physique pendant la phase active, avec un registre « déjà touché » par attaque.

## Engine Compatibility

| Field | Value |
|-------|-------|
| **Engine** | Godot 4.7 (GDScript) |
| **Domain** | Physics |
| **Layer** | Core |
| **Knowledge Risk** | MEDIUM (Jolt par défaut dans les versions récentes ; vérifier le comportement des requêtes de forme sous Godot 4.7) |
| **References Consulted** | `docs/engine-reference/godot/modules/physics.md`, `breaking-changes.md` |
| **Post-Cutoff APIs Used** | À vérifier : API des requêtes de forme avec Jolt en 4.7 |
| **Verification Required** | Requêtes de forme avec Jolt : résultats identiques entre deux exécutions ; coût à 60 ennemis |

> **Note**: Godot 4.7 est postérieur à la date de connaissance du modèle (VERSION.md) : toute API citée doit être
> vérifiée dans la documentation 4.7 avant implémentation.

## ADR Dependencies

| Field | Value |
|-------|-------|
| **Depends On** | ADR-0003, ADR-0006 (tick fixe 60 Hz) |
| **Enables** | None |
| **Blocks** | Épopées Combat, IA ennemie, Héros, Boss |
| **Ordering Note** | Rétro-documentation : le code actuel existe déjà ; les écarts sont listés dans Migration Plan. |

## Context

### Problem Statement
GDD Combat : phases préparation → active → récupération, zone balayée ; GDD IA R3 : un coup par cible et par attaque ; le dash traverse.

### Current State
Détection par distance/angle (`attack_range`, `attack_half_angle_deg`) et par distance au centre pour le bond, la lame et les orbes. Pas de balayage : un bond rapide peut « sauter » une cible entre deux images.

### Constraints
- Simulation à tick fixe 60 Hz (serveur)
- Déterminisme suffisant pour rejouer une partie avec la même graine

### Requirements
- Zones de forme quelconque (arc, cône, cercle, capsule)
- Balayage entre deux ticks
- Un coup par cible et par attaque
- Respect de l'invulnérabilité (dash, réapparition)

## Decision

Chaque `EnemyAttack` / attaque de héros décrit sa zone (forme, taille, décalage). Pendant la phase **Active**, `AttackRunner` exécute à chaque tick une requête de forme couvrant la position précédente → actuelle (capsule de balayage pour les formes mobiles), filtrée par calques (héros, ennemis, projectiles). Les cibles déjà touchées par cette attaque sont ignorées. Les arcs (combo) = requête sphère + filtre d'angle. Les projectiles utilisent un rayon (existant) pour les murs et une requête de forme pour les cibles. Calques : 1 monde, 2 héros, 3 ennemis, 4 projectiles ennemis, 5 projectiles de héros.

### Architecture Diagram
```
Phase Active (par tick) : forme(t-1 → t) --query--> candidats --filtre calque/angle/déjà touché/invulnérable--> Combat.apply(packet, target)
```

### Key Interfaces
`AttackRunner._query_active(prev_xform, xform) -> Array[Node3D]` ; `HitRegistry` par attaque ; `Combat.apply(packet: DamagePacket, target: Hurtbox)` (contrat du GDD Combat ; `DamagePacket` : base, type, source, recul, drapeaux, profondeur ; `Hurtbox` : équipe, invulnérabilité, profil).

### Implementation Guidelines
- Aucune détection de coup par simple distance dans les scripts d'entité (must never)
- La détection doit s'exécuter dans `_physics_process` à tick fixe (must)
- Une attaque doit toucher une cible au plus une fois (must)
- Les invulnérabilités sont vérifiées par Combat, pas par l'attaquant (must)

## Alternatives Considered

### Alternative 1: Area3D permanentes
- **Description**: Une Area3D par attaque activée/désactivée
- **Pros**: Visuel dans l'éditeur
- **Cons**: Signaux en retard d'une image, pas de balayage, ordre non déterministe
- **Estimated Effort**: Similaire
- **Rejection Reason**: Timing imprécis pour un jeu de réflexes

### Alternative 2: Distance/angle (actuel)
- **Description**: Calcul géométrique à la main
- **Pros**: Simple, sans physique
- **Cons**: Pas de balayage, formes limitées, code dupliqué
- **Estimated Effort**: Nul
- **Rejection Reason**: Ne respecte pas les GDD

## Consequences

### Positive
- Coups fiables même à grande vitesse
- Formes riches
- Code unique pour toutes les entités

### Negative
- Coût des requêtes à surveiller (60 ennemis)
- Réécriture des détections actuelles

### Neutral
- Les calques de collision deviennent une convention documentée

## Risks
- Coût CPU → requêtes seulement en phase Active ; budget mesuré (GDD IA CA-14)
- Différences de comportement Jolt → tests de déterminisme (GDD Hasard, IA CA-12)

## GDD Requirements Addressed

| GDD System | Requirement | How This ADR Addresses It |
|------------|-------------|--------------------------|
| combat-et-degats.md | Phases d'attaque, zone active, un coup par cible | Requêtes en phase Active + registre |
| ia-ennemie.md | R3 zone balayée, dash qui traverse | Capsule de balayage, vérification d'invulnérabilité |
| heros-et-competences.md | Lame touche à l'aller et au retour | Registre remis à zéro au retour |

## Performance Implications
- **CPU** : ~1 requête par attaque active et par tick ; cible < 0,5 ms par tick à 60 ennemis.
- **Memory** : négligeable.
- **Network** : aucun (serveur seul).

## Migration Plan
1. Créer `AttackRunner` avec requêtes. 2. Migrer le combo du héros, puis le bond du Rouillard, puis la lame et les orbes. 3. Supprimer les détections par distance.

**Rollback plan** : conserver l'ancien calcul derrière un drapeau de débogage le temps de comparer.

## Validation Criteria
Test : un bond à 14 m/s qui traverse un héros entre deux ticks le touche exactement une fois ; dash = 0 coup ; mesure de coût à 60 ennemis.

## Related
- ADR-0003
- design/gdd/combat-et-degats.md
- design/gdd/ia-ennemie.md
