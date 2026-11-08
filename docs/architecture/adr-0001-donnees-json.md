# ADR-0001: Données d'équilibrage en JSON versionné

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

Toutes les valeurs d'équilibrage (héros, ennemis, vagues, objets, XP, boss, feedback, audio) doivent pouvoir être réglées sans toucher au code et être identiques entre client et serveur. Décision : fichiers JSON dans `assets/data/` avec `schema_version`, un manifeste `data_manifest.json` portant `data_version` et un `content_hash`, chargés par un service unique `GameData` en lecture seule.

## Engine Compatibility

| Field | Value |
|-------|-------|
| **Engine** | Godot 4.7 (GDScript) |
| **Domain** | Core |
| **Layer** | Foundation |
| **Knowledge Risk** | MEDIUM (FileAccess/JSON stables, mais Godot 4.7 post-cutoff) |
| **References Consulted** | `docs/engine-reference/godot/VERSION.md`, `current-best-practices.md` |
| **Post-Cutoff APIs Used** | Aucune connue |
| **Verification Required** | Lecture de `res://` dans un export (fichiers `.json` inclus dans le filtre d'export) |

> **Note**: Godot 4.7 est postérieur à la date de connaissance du modèle (VERSION.md) : toute API citée doit être
> vérifiée dans la documentation 4.7 avant implémentation.

## ADR Dependencies

| Field | Value |
|-------|-------|
| **Depends On** | None |
| **Enables** | ADR-0006 (comparaison des versions de données à la connexion) |
| **Blocks** | Toutes les épopées de gameplay (valeurs de base) |
| **Ordering Note** | Rétro-documentation : le code actuel existe déjà ; les écarts sont listés dans Migration Plan. |

## Context

### Problem Statement
Le GDD Données d'équilibrage impose une règle « data-driven » ; les GDD suivants (Vagues, IA, Héros, Boss, Feedback, Sons) ajoutent chacun un fichier de données.

### Current State
`src/core/game_data.gd` charge déjà du JSON avec cache (`arena_waves.json`, `loot_items.json`, `progression.json`), mais beaucoup de valeurs restent dans des `@export` de scripts (`player.gd`, `enemy*.gd`, `boomerang.gd`). Pas de `schema_version`, pas de manifeste, pas de hachage.

### Constraints
- Outils 100 % gratuits, développeur solo débutant
- Multijoueur avec serveur qui fait autorité (données identiques exigées)
- Godot 4.7, GDScript

### Requirements
- Changer une valeur sans recompiler ni toucher au code
- Refuser une partie si client et serveur n'ont pas les mêmes données
- Valider la structure au chargement (erreur claire)

## Decision

Un autoload `GameData` charge au démarrage les fichiers listés dans `assets/data/data_manifest.json`, vérifie le `schema_version` de chacun, calcule `content_hash` (SHA-256 du contenu canonique) et expose des dictionnaires **en lecture seule**. Les scripts ne contiennent **aucune** valeur d'équilibrage : ils lisent `GameData.get_domain("enemies")["rouillard"]`, etc. Un validateur (test unitaire + outil en ligne de commande) vérifie les schémas.

### Architecture Diagram
```
assets/data/*.json --> GameData (autoload, cache, hash) --> systèmes (lecture seule)
                         |
                         +--> en-tête de partie (data_version, content_hash) --> Réseau / Profil
```

### Key Interfaces
`GameData.get_domain(name: String) -> Dictionary` (lecture seule ; ne pas nommer `get`, qui masque `Object.get()`) ; `GameData.get_state() -> Ready | Degraded` ; signal `data_reloaded` (développement) ; `GameData.data_version: int` ; `GameData.content_hash: String` ; `GameData.validate() -> Array[String]` (erreurs).

### Implementation Guidelines
- Toute valeur d'équilibrage doit vivre dans `assets/data/` (must)
- Un script ne doit jamais modifier un dictionnaire renvoyé par `GameData` (must never)
- Chaque fichier doit déclarer `schema_version` (must)
- Un nouveau fichier doit être ajouté au manifeste (must)

## Alternatives Considered

### Alternative 1: Ressources Godot (.tres)
- **Description**: Valeurs dans des Resources éditées dans l'inspecteur
- **Pros**: Typées, éditeur intégré
- **Cons**: Hachage et diff plus difficiles, moins lisibles hors Godot, outillage de validation plus lourd
- **Estimated Effort**: Similaire
- **Rejection Reason**: JSON plus simple à comparer, à valider et à générer (outils, IA)

### Alternative 2: Valeurs dans les scripts (@export)
- **Description**: État actuel
- **Pros**: Rien à faire
- **Cons**: Pas de comparaison client/serveur, réglage dispersé
- **Estimated Effort**: Nul
- **Rejection Reason**: Contraire à la règle data-driven

## Consequences

### Positive
- Réglage rapide sans code
- Comparaison client/serveur triviale
- Données faciles à générer et à relire

### Negative
- Pas de typage fort : il faut un validateur
- Migration de toutes les valeurs `@export` existantes

### Neutral
- Les scènes gardent leurs nœuds ; seules les valeurs migrent

## Risks
- Fichier JSON mal formé en production → validation au démarrage + refus de lancer une partie
- Hachage instable selon l'ordre des clés → JSON canonique (clés triées)

## GDD Requirements Addressed

| GDD System | Requirement | How This ADR Addresses It |
|------------|-------------|--------------------------|
| donnees-equilibrage.md | Règles 1 – 5 (JSON, schema_version, manifeste, data_version/content_hash) | Implémente directement ces règles |
| ia-ennemie.md / vagues-et-apparitions.md / heros-et-competences.md | Valeurs dans enemies.json, arena_waves.json, heroes/<id>.json | Emplacement unique des valeurs |
| profil-et-sauvegarde.md | data_version stockée avec les stats et la suspension | Fournit data_version |

## Performance Implications
- **CPU** : chargement au démarrage uniquement (< 50 ms pour < 1 Mo).
- **Memory** : < 2 Mo.
- **Load Time** : négligeable.
- **Network** : 1 entier + 1 hachage à la connexion.

## Migration Plan
1. Créer `data_manifest.json` et ajouter `schema_version` aux 3 fichiers existants. 2. Déplacer les `@export` d'équilibrage vers `enemies.json`, `heroes/fantassin.json`, `hero_controller.json`. 3. Renommer `progression.json` en `progression_xp.json` (GDD Données). 4. Ajouter le validateur.

**Rollback plan** : garder les `@export` comme valeurs de repli pendant la migration.

## Validation Criteria
Test : modifier une valeur JSON change le jeu sans toucher au code ; deux copies de données différentes produisent deux `content_hash` différents ; un fichier invalide est refusé avec un message clair.

## Related
- design/gdd/donnees-equilibrage.md
- src/core/game_data.gd
- ADR-0006
