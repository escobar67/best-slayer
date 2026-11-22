# ADR-0011: Cycle de vie de la partie : MatchServer, phases, pause solo et fin de partie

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

Les GDD parlent de `Match`, les ADR de `MatchContext` et `MatchServer`. Décision : `MatchServer` est l'unique machine d'états de la partie (mode, phases, horloge en ticks, réapparitions, victoire, défaite) ; `MatchContext` n'en est que la vue ; la pause n'existe qu'en solo et gèle toute la simulation en ticks ; les fins de partie sont émises une seule fois.

## Engine Compatibility

| Field | Value |
|-------|-------|
| **Engine** | Godot 4.7 (GDScript) |
| **Domain** | Core |
| **Layer** | Core |
| **Knowledge Risk** | LOW (SceneTree.paused et process_mode stables depuis Godot 4.0) |
| **References Consulted** | `docs/engine-reference/godot/current-best-practices.md` |
| **Post-Cutoff APIs Used** | Aucune |
| **Verification Required** | Vérifier que les nœuds d'interface en `PROCESS_MODE_ALWAYS` restent actifs en pause. |

> **Note**: Godot 4.7 est postérieur à la date de connaissance du modèle (VERSION.md) : toute API citée doit être
> vérifiée dans la documentation 4.7 avant implémentation.

## ADR Dependencies

| Field | Value |
|-------|-------|
| **Depends On** | ADR-0002, ADR-0006, ADR-0007, ADR-0009 |
| **Enables** | Épopées Gestion de partie, Vagues, Boss, HUD, Menus |
| **Blocks** | Épopées Gestion de partie, Vagues & apparitions, Boss scriptés |
| **Ordering Note** | Écrit après la revue d'architecture du 2026-11-08 ; résout le conflit n°2 (propriété de l'état de partie). |

## Context

### Problem Statement
Graine, horloge et phases étaient réclamées par trois constructions, et aucun ADR ne couvrait la pause solo ni les fins de partie.

### Current State
`wave_manager.gd` et le niveau gèrent vagues, victoire et K.O. sans modèle commun.

### Constraints
- Solo d'abord, coop et PVP ensuite
- Un processus héberge au plus une partie
- Durées exprimées en ticks (ADR-0006)

### Requirements
- Un seul propriétaire de l'état de partie
- Pause solo fidèle (simulation, délais et offres gelés)
- Abandon, défaite et victoire enregistrés une fois

## Decision

`MatchServer` (nœud de la scène de partie, un par processus) détient : `MatchMode` (ressource de données : règles de mort, victoire, déroulé), `master_seed`, `tick`, `phase`, la liste des héros et des ennemis, les compteurs de réapparition. Machine d'états : Préparation → Vagues / Boss / Pauses → Victoire | Défaite | Abandon → Terminée. `MatchContext` expose en lecture `heroes()`, `living_heroes()`, `enemies()`, `tick`, `seed_code` et relaie les signaux `phase_changed`, `hero_died`, `hero_respawned`, `match_won`, `match_lost`, `match_ended(stats)`. Pause : seulement si le mode est solo ; `MatchServer.set_paused(true)` fixe `get_tree().paused = true`, les nœuds de gameplay sont pausables, les menus et offres tournent en `PROCESS_MODE_ALWAYS`, et comme tous les délais sont en ticks, rien n'avance. En multijoueur, un menu s'affiche par-dessus sans pause et les offres restent en attente. `match_ended` n'est émis qu'une fois ; il déclenche l'écriture du profil (ADR-0009) et efface le marqueur de partie en cours. La suspension solo n'est possible qu'entre deux vagues.

### Architecture Diagram
```
MatchServer (état, tick, phases, flux Rng via ADR-0007)
  --> MatchContext (lecture) --> HUD, IA, Vagues, Feedback
  --> ProfileService.record_match(stats) à match_ended
  --> SuspendService (entre deux vagues, solo)
```

### Key Interfaces
`MatchServer.start(mode, heroes, seed)`, `set_paused(on)`, `request_suspend()`, `abort()` ; `MatchContext.heroes()`, `living_heroes()`, `enemies()`, `tick` ; signaux `phase_changed(phase)`, `hero_died(hero)`, `hero_respawned(hero)`, `match_won`, `match_lost`, `match_ended(stats)`.

### Implementation Guidelines
- Seul `MatchServer` modifie l'état de partie ; `MatchContext` est en lecture seule (must)
- Aucune pause en multijoueur (must never)
- Tous les délais de partie sont en ticks et suspendus par la pause (must)
- `match_ended` est émis une seule fois (must)
- Fermer l'application sans suspendre en solo = défaite (must)

## Alternatives Considered

### Alternative 1: Un `Match` autoload distinct de `MatchServer`
- **Pros**: Nom du GDD
- **Cons**: Duplique `MatchServer` et `MatchContext`
- **Rejection Reason**: Trois concepts pour un seul état

### Alternative 2: Pause par `Engine.time_scale = 0`
- **Pros**: Très simple
- **Cons**: Interdit par l'ADR-0005 en jeu, casse le serveur local
- **Rejection Reason**: ADR-0005

## Consequences

### Positive
- Un seul propriétaire de l'état
- Solo et multijoueur partagent le code
- Pause fidèle

### Negative
- Les scripts de niveau existants doivent déléguer à `MatchServer`

### Neutral
- Les conditions de victoire PVP restent à définir avec les Objectifs PVP (Alpha)

## Risks
- Nœud oublié en pause → test d'intégration de pause (ticks et délais inchangés après 10 s)
- Deux `match_ended` → test unitaire

## GDD Requirements Addressed

| GDD System | Requirement | How This ADR Addresses It |
|------------|-------------|--------------------------|
| gestion-de-partie.md | R1 à R12, pause, états | Machine d'états de `MatchServer` |
| ecran-d-amelioration.md | Pause à l'ouverture en solo, attente en multi | Règle de pause |
| profil-et-sauvegarde.md | Marqueur, suspension entre vagues | Intégration ADR-0009 |
| boss-scriptes.md / vagues-et-apparitions.md | Calendrier de partie | Phases du serveur |

## Performance Implications
- **CPU** : négligeable.
- **Memory** : négligeable.
- **Network** : phases et événements de fin répliqués par événement.

## Migration Plan
1. Créer `MatchServer` et `MatchMode` (données). 2. Déplacer victoire, K.O. et réapparition depuis le niveau. 3. Faire de `MatchContext` une façade. 4. Brancher la pause.

**Rollback plan** : le niveau actuel peut continuer à gérer les fins de partie tant que `MatchServer` n'est pas branché.

## Validation Criteria
GDD Gestion de partie CA-02 à CA-14 (dont CA-14 pause de 10 s) ; un seul `match_ended` par partie ; les ticks ne changent pas en pause.

## Précisions du 2026-11-22 (fin d'une partie en réseau, plan multijoueur E26, E27)

- **Hôte qui part** (décision Q7 A) : pas de migration d'hôte.
  - Départ voulu : l'invité reçoit la fin (`abandoned`), la compte comme une défaite et voit son écran de fin.
  - Plantage ou coupure : l'invité essaie de revenir pendant le délai de grâce (`reconnect_grace_s`, 60 s), puis
    revient au menu avec son bilan (vague, éliminations, PM gagnés).
  - Dans les deux cas, ses gains de méta sont gardés (ADR-0009, précisions du 2026-11-22).
- **Invité coupé** : son héros reste dans la partie, immobile et invulnérable, pendant le délai de grâce.
  - Retour avec son secret : même emplacement, même héros, objets, portefeuille et offres. L'hôte n'a rien perdu ;
    l'invité reçoit l'image complète des entités.
  - Après le délai : il quitte la partie (`MatchServer.leave`), comme un départ.
- `match_ended` reste émis une seule fois par partie, sur chaque poste.

## Related
- design/gdd/gestion-de-partie.md
- ADR-0002
- ADR-0006
- ADR-0009
