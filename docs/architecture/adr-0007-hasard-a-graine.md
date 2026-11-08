# ADR-0007: Hasard à graine : flux nommés dérivés par SHA-256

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

La rejouabilité (graine partageable), les relances et le multijoueur exigent un hasard reproductible et indépendant par usage. Décision : une graine maître par partie, des flux nommés (`arena`, `waves`, `spawns`, `enemy_ai`, `boss`, `loot:<slot>`…) dont la graine est dérivée par SHA-256, chacun avec son propre `RandomNumberGenerator`, et interdiction du hasard global hors cosmétique.

## Engine Compatibility

| Field | Value |
|-------|-------|
| **Engine** | Godot 4.7 (GDScript) |
| **Domain** | Core |
| **Layer** | Foundation |
| **Knowledge Risk** | MEDIUM (RandomNumberGenerator stable, mais son algorithme peut changer entre versions : vecteurs de test exigés) |
| **References Consulted** | `docs/engine-reference/godot/VERSION.md`, `current-best-practices.md` |
| **Post-Cutoff APIs Used** | Aucune connue |
| **Verification Required** | Vecteurs de test (golden) F1 et F3 du GDD Hasard rejoués à chaque montée de version |

> **Note**: Godot 4.7 est postérieur à la date de connaissance du modèle (VERSION.md) : toute API citée doit être
> vérifiée dans la documentation 4.7 avant implémentation.

## ADR Dependencies

| Field | Value |
|-------|-------|
| **Depends On** | None |
| **Enables** | ADR-0006 |
| **Blocks** | Épopées Vagues, IA, Objets, Boss |
| **Ordering Note** | Rétro-documentation : le code actuel existe déjà ; les écarts sont listés dans Migration Plan. |

## Context

### Problem Statement
GDD Hasard à graine R1 – R9 : flux indépendants, graine reproductible, état sauvegardable, serveur seul détenteur.

### Current State
`randf()`, `randf_range()` et `shuffle()` globaux dans `wave_manager.gd`, `enemy_ranged.gd`, `item_database.gd`.

### Constraints
- Reproductibilité par graine
- Ajouter un tirage dans un flux ne décale pas les autres
- Sauvegarde/restauration (suspension, Profil)

### Requirements
- Mêmes graine + mêmes actions → même partie
- Lint qui interdit le hasard global

## Decision

Autoload `Rng` : `begin_match(master_seed)`, `stream(name, slot := 0) -> GameRng` (création paresseuse, graine = F1 du GDD Hasard), primitives `int_range`, `float01`, `pick`, `pick_weighted`, `shuffle` ; `snapshot()` / `restore()` pour la suspension ; `cosmetic()` pour le hasard visuel/sonore. Liste fermée des noms de flux en constantes.

### Architecture Diagram
```
master_seed --SHA256(nom, slot)--> stream_seed --> RandomNumberGenerator par flux
Rng.cosmetic() séparé (variations de son, particules)
```

### Key Interfaces
`Rng.stream(name, slot) -> GameRng` ; `GameRng.int_range(a, b)`, `.float01()`, `.pick(arr)`, `.pick_weighted(arr, weights)`, `.shuffle(arr)` ; `Rng.snapshot() -> Dictionary`.

### Implementation Guidelines
- Aucun `randf`, `randi`, `randf_range`, `randi_range`, `randomize`, `shuffle`, `pick_random` dans le code de gameplay (must never)
- Un nouveau flux doit être ajouté à la liste fermée et au GDD Hasard (must)
- Seul le serveur appelle `Rng.stream` ; `Rng.stream` vérifie `multiplayer.is_server()` (must)

## Alternatives Considered

### Alternative 1: Un seul générateur global à graine
- **Description**: Tous les tirages dans le même générateur
- **Pros**: Simple
- **Cons**: Tout tirage ajouté décale toute la partie ; relances et multijoueur non reproductibles
- **Estimated Effort**: Moindre
- **Rejection Reason**: Contraire au GDD R2

### Alternative 2: Graine par flux par simple addition
- **Description**: seed + hash(nom)
- **Pros**: Simple
- **Cons**: Collisions et corrélations entre flux
- **Estimated Effort**: Moindre
- **Rejection Reason**: SHA-256 plus sûr et testable

## Consequences

### Positive
- Graines partageables fiables
- Relances indépendantes des offres
- Suspension et replays possibles

### Negative
- Petit coût de mise en place
- Vecteurs de test à maintenir

### Neutral
- Le hasard cosmétique reste libre

## Risks
- Changement d'algorithme du RandomNumberGenerator → vecteurs golden (GDD Hasard CA-02)

## GDD Requirements Addressed

| GDD System | Requirement | How This ADR Addresses It |
|------------|-------------|--------------------------|
| hasard-a-graine.md | R1 – R9, F1, F3 | Implémentation directe |
| vagues-et-apparitions.md | R14 flux waves et spawns | Flux nommés |
| profil-et-sauvegarde.md | F4 état des flux dans la suspension | snapshot/restore |

## Performance Implications
- **CPU** : négligeable (SHA-256 une fois par flux).
- **Memory** : négligeable.
- **Network** : aucun (les résultats sont répliqués, jamais les graines).

## Migration Plan
Créer `Rng`, remplacer les appels globaux dans les 3 fichiers, ajouter le lint (GDD Hasard CA-07).

**Rollback plan** : aucun besoin ; changement localisé.

## Validation Criteria
GDD Hasard CA-01 à CA-07 ; Vagues CA-13 ; IA CA-12.

## Related
- design/gdd/hasard-a-graine.md
- ADR-0006
