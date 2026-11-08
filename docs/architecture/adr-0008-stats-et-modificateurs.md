# ADR-0008: Stats et modificateurs : bloc de stats unique par combattant

## Status

Accepted

> **Who may move this to `Accepted`: the user, or `technical-director` on the
> user's explicit confirmation. No other agent, and no skill on its own.**
> Accepté sur instruction explicite de l'auteur le 2026-11-08 (« fais tout »).

## Date

2026-11-08

## Last Verified

2026-11-08

## Decision Makers

Juan David (auteur) + Claude

## Summary

Objets, niveaux, mutateurs, comeback et artisanat modifient les mêmes stats. Décision : un `StatBlock` par combattant, propriétaire unique des stats, avec un catalogue fermé, trois couches de modificateurs (plat, additif, multiplicatif) étiquetés par source, un cache recalculé à la modification et des signaux `stat_changed`.

## Engine Compatibility

| Field | Value |
|-------|-------|
| **Engine** | Godot 4.7 (GDScript) |
| **Domain** | Core |
| **Layer** | Core |
| **Knowledge Risk** | LOW (Resource, RefCounted et signaux stables depuis Godot 4.0) |
| **References Consulted** | `docs/engine-reference/godot/current-best-practices.md` |
| **Post-Cutoff APIs Used** | Aucune |
| **Verification Required** | Aucune |

> **Note**: Godot 4.7 est postérieur à la date de connaissance du modèle (VERSION.md) : toute API citée doit être
> vérifiée dans la documentation 4.7 avant implémentation.

## ADR Dependencies

| Field | Value |
|-------|-------|
| **Depends On** | ADR-0001, ADR-0002 |
| **Enables** | ADR-0003 (composant `Stats`), épopées Objets, XP, Héros, Mutateurs |
| **Blocks** | Épopées Combat, Objets, XP, Héros, IA ennemie |
| **Ordering Note** | Écrit après la revue d'architecture du 2026-11-08 pour combler une lacune Core. |

## Context

### Problem Statement
Le GDD Stats & modificateurs impose un propriétaire unique des stats : sans lui, chaque système écrirait directement dans le héros (le `player.gd` actuel de 676 lignes en est l'exemple).

### Current State
Les stats sont des variables de `player.gd` et des `@export` des ennemis, modifiées directement par les objets et les niveaux.

### Constraints
- Serveur qui fait autorité (ADR-0006)
- Valeurs de base dans les données (ADR-0001)
- Débutant solo : API minimale

### Requirements
- Ajouter, retirer et faire expirer des modificateurs par source
- Plafonds et planchers par stat
- Décomposition par source pour l'interface (touche Tab)

## Decision

`StatBlock` (RefCounted, un par combattant, créé à l'apparition et détruit à la mort ou en fin de partie) détient le catalogue fermé de stats lu dans `assets/data/stats.json` (défaut, plancher, plafond). Trois couches appliquées dans l'ordre : `flat`, puis `add` (les pourcentages s'additionnent), puis `mult` (réservée aux effets rares), puis bornage. Chaque modificateur porte `source` (`item:<id>`, `level`, `mutator:<id>`, `comeback`, `craft:<id>`, `buff:<id>`) et une durée en ticks ou permanente. La valeur finale est mise en cache et recalculée seulement à l'ajout, au retrait ou à l'expiration. Les expirations sont vérifiées au tick, jamais à l'image. Le serveur seul modifie les blocs ; les clients reçoivent les valeurs finales et la liste des sources pour l'affichage.

### Architecture Diagram
```
Objets / Niveaux / Mutateurs --add_modifier(stat, layer, value, source, ticks)--> StatBlock (serveur)
StatBlock --stat_changed(stat, old, new)--> HUD, Feedback, Combat
StatBlock --valeurs finales + sources--> clients (affichage)
```

### Key Interfaces
`StatBlock.add_modifier(stat, layer, value, source, duration_ticks := -1)` ; `remove_source(source)` ; `get_stat(stat) -> float` (nommé `get_stat`, car `get` masque `Object.get()`) ; `get_breakdown(stat) -> Array` ; signal `stat_changed(stat, old, new)`.

### Implementation Guidelines
- Un système ne doit jamais écrire une stat directement dans un héros ou un ennemi (must never)
- Toute stat doit appartenir au catalogue fermé ; une stat inconnue est une erreur (must)
- La couche `mult` est réservée aux effets épiques, légendaires, Uniques, mutateurs et comeback (must)
- La méta-progression ne fournit jamais de modificateur (must never)
- Les durées sont en ticks (must)

## Alternatives Considered

### Alternative 1: Variables directes dans le héros (actuel)
- **Pros**: Rien à faire
- **Cons**: Pas de source, pas de retrait propre, pas de plafond commun, impossible à répliquer
- **Rejection Reason**: Contraire au GDD Stats

### Alternative 2: Calcul des stats à chaque image
- **Pros**: Toujours à jour
- **Cons**: Coût inutile à 60 ennemis, difficile à déboguer
- **Rejection Reason**: Cache recalculé à la modification suffit

## Consequences

### Positive
- Un seul endroit pour raisonner sur les builds
- Décomposition par source gratuite
- Réplication simple (valeurs finales)

### Negative
- Refactor de `player.gd` et des objets existants

### Neutral
- Les stats de base restent dans les données (ADR-0001)

## Risks
- Plafonds mal réglés : tests de formules et `/balance-check`
- Oubli de retrait d'une source : test d'intégration de fin de partie (tous les blocs détruits)

## GDD Requirements Addressed

| GDD System | Requirement | How This ADR Addresses It |
|------------|-------------|--------------------------|
| stats-et-modificateurs.md | Règles 1 à 9 | Implémentation directe |
| objets-et-raretes.md | Couches par rareté, stat `luck` | Utilise `add_modifier` |
| xp-et-niveaux.md | Source `level` | Modificateurs permanents |

## Performance Implications
- **CPU** : recalcul seulement à la modification ; négligeable.
- **Memory** : un petit dictionnaire par combattant.
- **Network** : valeurs finales uniquement.

## Migration Plan
1. Créer `StatBlock` et `stats.json`. 2. Migrer les stats de `player.gd` et des ennemis. 3. Convertir `loot_items.json` au format couches explicites.

**Rollback plan** : migration stat par stat, chaque étape testée.

## Validation Criteria
Tests des formules F1 à F7 du GDD Stats ; retirer une source retire tous ses modificateurs ; une stat à son plafond est signalée.

## Related
- design/gdd/stats-et-modificateurs.md
- ADR-0001
- ADR-0003
