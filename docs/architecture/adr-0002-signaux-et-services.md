# ADR-0002: Communication par signaux et services (autoloads)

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

Les systèmes (Combat, XP, Objets, HUD, Feedback, Sons…) doivent réagir aux mêmes événements sans dépendre les uns des autres. Décision : chaque système émet des **signaux** typés pour ses événements ; quelques **autoloads** (services) seulement pour l'état global (GameData, Rng, Profile, Settings, Feedback, Audio) ; interdiction de chercher des nœuds par groupe pour obtenir « le joueur ».

## Engine Compatibility

| Field | Value |
|-------|-------|
| **Engine** | Godot 4.7 (GDScript) |
| **Domain** | Core |
| **Layer** | Foundation |
| **Knowledge Risk** | LOW (signaux et autoloads stables depuis Godot 4.0) |
| **References Consulted** | `docs/engine-reference/godot/current-best-practices.md` |
| **Post-Cutoff APIs Used** | Aucune |
| **Verification Required** | Aucune |

> **Note**: Godot 4.7 est postérieur à la date de connaissance du modèle (VERSION.md) : toute API citée doit être
> vérifiée dans la documentation 4.7 avant implémentation.

## ADR Dependencies

| Field | Value |
|-------|-------|
| **Depends On** | None |
| **Enables** | ADR-0003, ADR-0005, ADR-0006 |
| **Blocks** | Épopées HUD, Feedback, Sons, Objets |
| **Ordering Note** | Rétro-documentation : le code actuel existe déjà ; les écarts sont listés dans Migration Plan. |

## Context

### Problem Statement
Les GDD décrivent de nombreux événements écoutés par plusieurs systèmes (Combat R11 : `hit_landed`, `killed`…), et le passage au multijoueur interdit l'hypothèse d'un joueur unique.

### Current State
Le code utilise déjà des signaux (`died`, `health_changed`, `leveled_up`, `wave_started`…), mais aussi `get_tree().get_first_node_in_group("player")` dans les ennemis, le HUD, l'écran d'amélioration et les vagues : couplage fort et joueur unique.

### Constraints
- Multijoueur (N héros) dès l'architecture
- Débutant : peu de concepts, lisibles

### Requirements
- Un système peut s'abonner à un événement sans modifier l'émetteur
- Aucun système de gameplay ne suppose un joueur unique

## Decision

1) Chaque système **possède** ses signaux et les documente dans son GDD (section Interface). 2) Les consommateurs s'abonnent via la scène qui les assemble (le niveau ou la partie) ou via le service concerné. 3) Services autorisés (autoloads) : `GameData`, `Rng`, `ProfileService`, `SettingsService`, `Feedback`, `Audio`, `Combat` (service sans état : résolution des dégâts, voir ADR-0004), `MatchContext` (façade en lecture seule du `MatchServer` du processus : accès aux héros, ennemis, horloge de la partie en cours). 4) Les listes d'entités (héros vivants, ennemis) s'obtiennent par `MatchContext`, jamais par groupe global.

### Architecture Diagram
```
Combat --hit_landed/killed--> [XP, Objets, Feedback, Audio, HUD]
MatchContext : heroes[], enemies[], clock, seed
Autoloads : GameData | Rng | ProfileService | SettingsService | Feedback | Audio | MatchContext
```

### Key Interfaces
`MatchContext.heroes() -> Array[Hero]`, `MatchContext.living_heroes()`, `MatchContext.enemies()`, `MatchContext.tick`, signaux `hero_joined(hero)`, `hero_left(hero)`.

### Implementation Guidelines
- Un système de gameplay ne doit jamais appeler `get_first_node_in_group("player")` (must never)
- Un nouvel événement transversal doit être un signal documenté dans le GDD de son émetteur (must)
- Ne pas créer de nouvel autoload sans ADR (must never)
- Les signaux portent des données, pas des références à l'UI (must)

## Alternatives Considered

### Alternative 1: Bus d'événements global unique
- **Description**: Un autoload `EventBus` avec tous les signaux du jeu
- **Pros**: Très simple à brancher
- **Cons**: Tout le monde dépend de tout, difficile à suivre, noms en collision
- **Estimated Effort**: Moindre
- **Rejection Reason**: Couplage caché ; contraire à l'esprit « chaque système possède ses événements »

### Alternative 2: Appels directs
- **Description**: Les systèmes s'appellent entre eux
- **Pros**: Explicite
- **Cons**: Dépendances circulaires, multijoueur difficile
- **Estimated Effort**: Moindre
- **Rejection Reason**: Couplage fort

## Consequences

### Positive
- Systèmes testables séparément
- N héros pris en charge
- Ajout facile d'effets (Feedback, Sons)

### Negative
- Un peu plus de câblage dans les scènes d'assemblage
- Refactor des usages de groupe actuels

### Neutral
- Les groupes Godot restent utilisables pour des requêtes physiques locales (ex. ennemis dans une zone)

## Risks
- Abonnements oubliés → test d'intégration par épopée qui vérifie les connexions
- Signaux émis pendant la destruction d'un nœud → vérifier `is_instance_valid`

## GDD Requirements Addressed

| GDD System | Requirement | How This ADR Addresses It |
|------------|-------------|--------------------------|
| combat-et-degats.md | R11 Événements de combat écoutés par plusieurs systèmes | Signaux possédés par Combat |
| controleur-du-heros.md | R8 contrôleur écrit pour N héros | MatchContext au lieu du groupe player |
| ia-ennemie.md | R4 cible par menace parmi les héros ciblables | MatchContext.living_heroes() |

## Performance Implications
- **CPU** : négligeable (appels de signaux).
- **Memory** : négligeable.
- **Network** : aucun (les signaux sont locaux ; la réplication relève d'ADR-0006).

## Migration Plan
Remplacer tous les usages de `get_first_node_in_group("player")` (enemy_base, projectile, hud, levelup_ui, wave_manager) par `MatchContext`. Ajouter `MatchContext` comme autoload. **Propriété de l'état de partie** : `MatchServer` (ADR-0006) est le seul propriétaire de la graine, de l'horloge, des phases et des flux de hasard ; `MatchContext` ne fait que les exposer en lecture. Un processus héberge au plus une partie (solo ou hôte coop : le client local lit le même état).

**Rollback plan** : `MatchContext` peut temporairement renvoyer le groupe `player`.

## Validation Criteria
Lint : aucun `get_first_node_in_group("player")` dans `src/gameplay/` ; test : 2 héros dans une scène de test, les ennemis et le HUD fonctionnent.

## Related
- ADR-0003
- ADR-0006
- design/gdd/combat-et-degats.md
