# ADR-0012: Budget de performance : 60 fps, 16,6 ms par image et plafonds de contenu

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

Plusieurs ADR fixent des budgets locaux (requêtes de coups, réseau) sans budget global. Décision : un budget par image réparti entre simulation, IA, physique, rendu, interface et audio, des plafonds de contenu (60 ennemis, 48 voix, 2 000 appels de dessin) et des mesures obligatoires avant chaque jalon.

## Engine Compatibility

| Field | Value |
|-------|-------|
| **Engine** | Godot 4.7 (GDScript) |
| **Domain** | Core |
| **Layer** | Foundation |
| **Knowledge Risk** | MEDIUM (Forward+ et Jolt à mesurer sur le PC cible, RTX 4060) |
| **References Consulted** | `docs/engine-reference/godot/modules/physics.md`, `rendering.md`, `.claude/docs/technical-preferences.md` |
| **Post-Cutoff APIs Used** | Aucune |
| **Verification Required** | Mesurer avec le profileur de Godot sur le PC cible ; les répartitions ci-dessous sont des cibles à confirmer. |

> **Note**: Godot 4.7 est postérieur à la date de connaissance du modèle (VERSION.md) : toute API citée doit être
> vérifiée dans la documentation 4.7 avant implémentation.

## ADR Dependencies

| Field | Value |
|-------|-------|
| **Depends On** | ADR-0004, ADR-0006 |
| **Enables** | Épopées IA ennemie, Vagues, Feedback, Sons |
| **Blocks** | Aucun (garde-fou transversal) |
| **Ordering Note** | Écrit après la revue d'architecture du 2026-11-08 pour combler une lacune transversale. |

## Context

### Problem Statement
Le GDD Vagues plafonne à 60 ennemis vivants, le GDD IA fixe une pensée à 20 Hz et l'ADR-0004 vise 0,5 ms de requêtes par tick, mais personne ne tient le total.

### Current State
Aucun budget mesuré ; le jeu tourne avec 6 à 30 ennemis.

### Constraints
- Cible PC milieu de gamme (RTX 4060)
- 60 fps, soit 16,6 ms par image
- Simulation à 60 Hz fixe (ADR-0006)

### Requirements
- Un plafond clair par système
- Mesure reproductible à 60 ennemis
- Dégradation maîtrisée plutôt que chute d'images

## Decision

Cibles par image (ms, à confirmer par mesure) : simulation de gameplay 3,0 (dont IA 1,5 et requêtes de coups 0,5 selon ADR-0004) ; physique Jolt 3,0 ; rendu 7,0 ; interface et Feedback 1,0 ; audio 0,5 ; marge 2,1. Plafonds de contenu : 60 ennemis vivants (GDD Vagues), 2 000 appels de dessin, 48 voix audio dont 4 instances par son, effets de Feedback réduits au-delà du budget de lisibilité. Mémoire (provisoire) : 3 072 Mo de RAM et 4 096 Mo de VRAM, à confirmer au profilage. Une scène de test « 60 ennemis » est mesurée à chaque jalon (`/perf-profile`) ; un dépassement de 10 % bloque le jalon. En cas de dépassement, l'ordre de dégradation est : effets P4 puis P3 (ADR-0005), puis ombres, puis fréquence de pensée de l'IA (jamais la fréquence de simulation).

### Architecture Diagram
```
16,6 ms : Simulation 3,0 | Physique 3,0 | Rendu 7,0 | UI+Feedback 1,0 | Audio 0,5 | Marge 2,1
```

### Key Interfaces
Scène de test `tests/perf/arena_60_enemies.tscn` ; commande de mesure `/perf-profile`.

### Implementation Guidelines
- Ne jamais dépasser 60 ennemis vivants, quel que soit le nombre de joueurs (must never)
- Mesurer à 60 ennemis avant chaque jalon (must)
- Ne jamais réduire la fréquence de simulation de 60 Hz pour tenir le budget (must never)
- Tout nouvel effet récurrent déclare son coût estimé dans son GDD (must)

## Alternatives Considered

### Alternative 1: Aucun budget global
- **Pros**: Rien à faire
- **Cons**: Les budgets locaux s'additionnent sans contrôle
- **Rejection Reason**: Risque de dépassement découvert tard

### Alternative 2: Simulation à fréquence variable
- **Pros**: Tient le budget facilement
- **Cons**: Casse le déterminisme et le réseau
- **Rejection Reason**: ADR-0006

## Consequences

### Positive
- Les dépassements se voient tôt
- Ordre de dégradation connu

### Negative
- Une scène de mesure à maintenir

### Neutral
- Les valeurs sont des cibles, ajustées après la première mesure

## Risks
- Cibles irréalistes → première mesure dès que 30 ennemis sont jouables, puis révision par ADR
- Plafond mémoire provisoire → à confirmer

## GDD Requirements Addressed

| GDD System | Requirement | How This ADR Addresses It |
|------------|-------------|--------------------------|
| vagues-et-apparitions.md | R15 plafond de 60 ennemis | Plafond de contenu |
| ia-ennemie.md | Pensée à 20 Hz, budget de performance | Budget IA 1,5 ms |
| feedback-et-juice.md | Budget de lisibilité | Ordre de dégradation |
| sons-et-musique.md | 48 voix, 4 instances | Plafond audio |

## Performance Implications
- **CPU** : voir la répartition ci-dessus.
- **Memory** : 3 072 Mo RAM, 4 096 Mo VRAM (provisoire).
- **Load Time** : écran titre → première vague en moins de 20 s (GDD Menus).

## Migration Plan
1. Créer la scène de test à 60 ennemis. 2. Première mesure, puis ajuster les cibles. 3. Mettre à jour `technical-preferences.md` (plafond mémoire).

**Rollback plan** : sans objet.

## Validation Criteria
Scène de test à 60 ennemis : image moyenne ≤ 16,6 ms et pire image ≤ 20 ms sur le PC cible.

## Related
- ADR-0004
- ADR-0005
- ADR-0006
- .claude/docs/technical-preferences.md
