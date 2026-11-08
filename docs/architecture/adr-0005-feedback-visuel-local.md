# ADR-0005: Feedback visuel local : arrêt sur image sans ralentir la simulation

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

Le « juice » (arrêt sur image, secousses, flashs) ne doit jamais modifier la simulation, sinon le multijoueur et le déterminisme cassent. Décision : un service `Feedback` purement visuel et local ; l'arrêt sur image fige l'affichage (animations, caméra) des nœuds concernés et non `Engine.time_scale`.

## Engine Compatibility

| Field | Value |
|-------|-------|
| **Engine** | Godot 4.7 (GDScript) |
| **Domain** | Rendering |
| **Layer** | Presentation |
| **Knowledge Risk** | LOW (Tweens, AnimationPlayer, Camera3D stables) |
| **References Consulted** | `docs/engine-reference/godot/modules/rendering.md`, `animation.md` |
| **Post-Cutoff APIs Used** | Aucune |
| **Verification Required** | Aucune |

> **Note**: Godot 4.7 est postérieur à la date de connaissance du modèle (VERSION.md) : toute API citée doit être
> vérifiée dans la documentation 4.7 avant implémentation.

## ADR Dependencies

| Field | Value |
|-------|-------|
| **Depends On** | ADR-0002 |
| **Enables** | None |
| **Blocks** | Épopée Feedback & juice |
| **Ordering Note** | Rétro-documentation : le code actuel existe déjà ; les écarts sont listés dans Migration Plan. |

## Context

### Problem Statement
GDD Feedback R1 : effets visuels et locaux uniquement ; R6 : arrêts sur image non cumulés ; multijoueur prévu.

### Current State
`player.gd::_hit_stop` met `Engine.time_scale = 0.05` (global) et les arrêts se chevauchent (le premier qui finit remet 1.0).

### Constraints
- Serveur qui fait autorité (la simulation ne peut pas être ralentie par un client)
- Tick fixe 60 Hz

### Requirements
- Arrêt sur image ressenti identique à l'actuel
- Simulation strictement inchangée
- Réglages d'accessibilité

## Decision

`Feedback` (autoload) reçoit les événements (signaux de Combat, ADR-0002) et applique : *hitstop* = pause des `AnimationPlayer`/tweens visuels de l'attaquant et de la cible et gel de la caméra pendant `max(fin_actuelle, maintenant + durée)` ; *shake* = trauma sur la caméra locale ; *flash*, *numbers*, *rings* = nœuds visuels. Toutes les valeurs viennent de `feedback.json`. Aucun appel à `Engine.time_scale` hors du ralenti cinématique de fin de partie (solo uniquement).

### Architecture Diagram
```
Combat (simulation) --signal--> Feedback (client) --> animations figées / caméra / effets
                         (aucun retour vers la simulation)
```

### Key Interfaces
`Feedback.hitstop(duration_ticks, nodes)` (durées fournies en ticks par Combat F9, converties à 60 Hz), `Feedback.shake(trauma)`, `Feedback.number(pos, amount, type, crit)`, `Feedback.flash(node, color)`.

### Implementation Guidelines
- Ne jamais modifier `Engine.time_scale` en jeu (must never)
- Feedback ne doit jamais écrire dans l'état de la simulation (must never)
- Les arrêts se prolongent au plus long, plafond 120 ms par seconde, valeur propriété de `feedback.json` (must ; le GDD Combat F9 y renvoie)

## Alternatives Considered

### Alternative 1: Engine.time_scale (actuel)
- **Description**: Ralentir tout le jeu
- **Pros**: Très simple, ressenti fort
- **Cons**: Global, casse le multijoueur et le déterminisme
- **Estimated Effort**: Nul
- **Rejection Reason**: Incompatible avec le serveur qui fait autorité

### Alternative 2: Ralentir uniquement les entités concernées dans la simulation
- **Description**: Gel physique local
- **Pros**: Ressenti proche
- **Cons**: Modifie la simulation, désynchronise
- **Estimated Effort**: Plus élevé
- **Rejection Reason**: Contraire au GDD Feedback R1

## Consequences

### Positive
- Compatible multijoueur
- Simulation déterministe
- Accessibilité simple (réglages)

### Negative
- Le gel doit couvrir animations et effets : plus de travail que time_scale

### Neutral
- La sensation peut différer légèrement de l'actuel : à régler au test

## Risks
- Arrêt qui ne fige pas tout ce qui est visible → liste de nœuds visuels par entité

## GDD Requirements Addressed

| GDD System | Requirement | How This ADR Addresses It |
|------------|-------------|--------------------------|
| feedback-et-juice.md | R1 visuel et local, R6 cumul, R8 accessibilité | Service local, sans time_scale |
| combat-et-degats.md | Événements de combat | Abonnement aux signaux |

## Performance Implications
- **CPU** : faible.
- **Memory** : faible (réserve d'effets réutilisés).
- **Network** : aucun.

## Migration Plan
Remplacer `_hit_stop` par `Feedback.hitstop` ; déplacer `add_shake`, `_flash`, `Fx.*` vers le service.

**Rollback plan** : `Feedback.hitstop` peut temporairement appeler l'ancien comportement en solo.

## Validation Criteria
GDD Feedback CA-01 (simulation identique avec/sans effets) et CA-02 (cumul).

## Related
- design/gdd/feedback-et-juice.md
- src/core/fx.gd
- ADR-0002
