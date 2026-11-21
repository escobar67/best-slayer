# ADR-0006: Simulation à tick fixe 60 Hz avec serveur qui fait autorité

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

Le jeu deviendra coopératif puis PVP ; tout le gameplay doit donc être pensé dès maintenant pour un serveur qui fait autorité. Décision : simulation de gameplay à tick fixe 60 Hz (`_physics_process`), un serveur (local en solo) qui détient l'état et le hasard, des clients qui envoient leurs entrées, prédisent leur héros et interpolent le reste, via le multijoueur haut niveau de Godot (ENet).

## Engine Compatibility

| Field | Value |
|-------|-------|
| **Engine** | Godot 4.7 (GDScript) |
| **Domain** | Networking |
| **Layer** | Foundation |
| **Knowledge Risk** | HIGH (réseau Godot 4.x a évolué ; 4.7 post-cutoff) |
| **References Consulted** | `docs/engine-reference/godot/modules/networking.md`, `breaking-changes.md` |
| **Post-Cutoff APIs Used** | À vérifier : MultiplayerSynchronizer / MultiplayerSpawner et RPC en 4.7 |
| **Verification Required** | Prototype réseau à 2 joueurs en local avant l'Alpha ; mesure de bande passante |

> **Note**: Godot 4.7 est postérieur à la date de connaissance du modèle (VERSION.md) : toute API citée doit être
> vérifiée dans la documentation 4.7 avant implémentation.

## ADR Dependencies

| Field | Value |
|-------|-------|
| **Depends On** | ADR-0001, ADR-0002, ADR-0007 |
| **Enables** | None |
| **Blocks** | Épopées Réseau (Alpha) ; contrainte de conception pour toutes les épopées MVP |
| **Ordering Note** | Rétro-documentation : le code actuel existe déjà ; les écarts sont listés dans Migration Plan. |

## Context

### Problem Statement
GDD Contrôleur R8, Gestion de partie R1/R12, Hasard R7, Objets R11 : serveur qui fait autorité ; multijoueur en Alpha mais préparé dès le MVP.

### Current State
Jeu solo, logique dans `_process` et `_physics_process` mélangés, temps variable (`delta`), un seul joueur.

### Constraints
- Solo d'abord (MVP), coop/PVP ensuite sans tout réécrire
- Outils gratuits (ENet intégré)
- Physique Jolt 60 Hz (technical-preferences)

### Requirements
- Le solo tourne avec un serveur local (même code)
- Aucune décision de gameplay prise par un client
- Reconnexion possible (emplacement réservé)

## Decision

1) Toute logique de gameplay s'exécute dans `_physics_process` à 60 Hz et compte en **ticks** (durées des GDD converties en ticks). 2) Un nœud `MatchServer` détient l'état de partie, les flux de hasard (ADR-0007) et valide les actions (offres, compétences). 3) En solo, `MatchServer` tourne dans le même processus (`OfflineMultiplayerPeer`). 4) Les clients envoient des entrées horodatées par tick ; le client prédit son héros et se corrige ; le reste est interpolé. 5) Les événements à afficher (phases d'attaque, coups) sont répliqués avec le tick de début. 6) Connexion refusée si `data_version` ou `content_hash` diffèrent (ADR-0001).

### Architecture Diagram
```
Client : entrées(tick) --> Serveur : simulation 60 Hz + Rng + validation --> état/événements(tick) --> Clients (prédiction héros local, interpolation du reste)
Solo : Client et Serveur dans le même processus
```

### Key Interfaces
`MatchServer.submit_input(slot, tick, input)`, `MatchServer.request_offer_choice(slot, offer_id, index)`, réplication d'état par `MultiplayerSynchronizer` (à confirmer en 4.7).

### Implementation Guidelines
- Aucune logique de gameplay dans `_process` (must never)
- Les durées de gameplay sont exprimées en ticks (must)
- Un client ne tire jamais de hasard de gameplay ni ne valide une action (must never)
- Tout code de gameplay doit fonctionner avec N héros (must)

## Alternatives Considered

### Alternative 1: Pair-à-pair à verrouillage (lockstep)
- **Description**: Tous les pairs simulent avec les mêmes entrées
- **Pros**: Peu de bande passante
- **Cons**: Déterminisme flottant parfait exigé (physique), triche facile, latence du plus lent
- **Estimated Effort**: Élevé
- **Rejection Reason**: Trop fragile avec la physique et le PVP

### Alternative 2: Solo d'abord, réseau plus tard
- **Description**: Ne rien préparer
- **Pros**: Plus rapide au début
- **Cons**: Réécriture probable de tout le gameplay
- **Estimated Effort**: Très élevé plus tard
- **Rejection Reason**: Contraire à la décision de l'auteur (« préparer le réseau maintenant »)

## Consequences

### Positive
- Coop et PVP possibles sans réécriture
- Anti-triche de base (serveur)
- Solo et multi partagent le code

### Negative
- Discipline des ticks dès le MVP
- Complexité de la prédiction client à l'Alpha

### Neutral
- Le serveur dédié (hébergement) est une décision séparée (Alpha)

## Risks
- API réseau 4.7 différente de la connaissance du modèle → vérifier la doc et prototyper tôt
- Bande passante avec 60 ennemis → réplication par événements et compression des positions

## GDD Requirements Addressed

| GDD System | Requirement | How This ADR Addresses It |
|------------|-------------|--------------------------|
| controleur-du-heros.md | R8 serveur + prédiction client | Architecture client/serveur |
| gestion-de-partie.md | R1, R12 autorité, ordre du tick | MatchServer et tick fixe |
| hasard-a-graine.md | R7 le serveur détient les flux | Rng côté serveur seulement |
| objets-et-raretes.md | R11 serveur valide les choix | Requêtes de choix validées |

## Performance Implications
- **CPU** : simulation 60 Hz côté serveur (solo : même machine).
- **Memory** : faible.
- **Network** : ~~cible < 64 kbit/s par client en coop à 4~~ — **remplacé le 2026-11-21** (ADR-0015/0016 acceptés par
  Juan David) : < 40 ko/s descendants et < 6 ko/s montants par invité, envoi de l'hôte plafonné à 60 % de son débit
  montant mesuré ; mesuré au prototype : 22,95 ko/s à 20 instantanés/s (`prototypes/reseau-2-instances/RAPPORT.md`).

## Migration Plan
MVP : convertir la logique en ticks et `_physics_process`, introduire `MatchServer` local et `MatchContext` (ADR-0002) ; Alpha : réplication, prédiction, connexion.

**Rollback plan** : le mode solo reste fonctionnel avec le serveur local même si le réseau est repoussé.

## Validation Criteria
Le solo tourne entièrement via `MatchServer` local ; test Hasard CA-06 (0 tirage côté client) ; prototype à 2 clients avant l'Alpha.

## Related
- ADR-0001
- ADR-0002
- ADR-0007
- design/gdd/controleur-du-heros.md
- design/gdd/gestion-de-partie.md
