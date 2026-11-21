# ADR-0010: Entrées : actions de la carte d'entrées, remappage et manette partielle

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

Le contrôle est clavier-souris en priorité, remappable dès le MVP, manette partielle. Décision : toutes les actions de jeu sont des actions nommées de la carte d'entrées Godot, lues uniquement par un composant d'entrée local qui produit un paquet d'entrées horodaté par tick, envoyé au serveur (ADR-0006).

## Engine Compatibility

| Field | Value |
|-------|-------|
| **Engine** | Godot 4.7 (GDScript) |
| **Domain** | Input |
| **Layer** | Foundation |
| **Knowledge Risk** | MEDIUM (4.7 : souris et clavier ne rapportent plus `device == 0`) |
| **References Consulted** | `docs/engine-reference/godot/modules/input.md`, `deprecated-apis.md` |
| **Post-Cutoff APIs Used** | Aucune connue |
| **Verification Required** | Vérifier le comportement de `InputMap` et du remappage à l'exécution en 4.7 ; ne jamais tester `event.device == 0`. |

> **Note**: Godot 4.7 est postérieur à la date de connaissance du modèle (VERSION.md) : toute API citée doit être
> vérifiée dans la documentation 4.7 avant implémentation.

## ADR Dependencies

| Field | Value |
|-------|-------|
| **Depends On** | ADR-0006 |
| **Enables** | Épopées Contrôleur, Menus (remappage), Tutoriel |
| **Blocks** | Épopées Contrôleur, Menus & hub |
| **Ordering Note** | Écrit après la revue d'architecture du 2026-11-08 pour combler une lacune Foundation. |

## Context

### Problem Statement
Le GDD Contrôleur R7 impose des touches remappables et R8 un serveur qui fait autorité ; aucun ADR ne décrit comment les entrées deviennent des commandes simulées.

### Current State
Le code lit les entrées directement dans `player.gd`.

### Constraints
- Touches physiques (ZQSD en AZERTY = WASD en QWERTY)
- Souris capturée en jeu, libérée dans les menus
- Manette partielle

### Requirements
- Remappage persistant
- Une seule source d'entrées pour la simulation
- N héros : seul le héros local lit le clavier

## Decision

Actions déclarées dans la carte d'entrées du projet : `move_left/right/forward/back`, `jump`, `dash`, `attack`, `skill`, `ultimate`, `open_offer`, `interact`, `pause`, avec valeurs par défaut physiques. Un nœud `LocalInput` (héros local uniquement) lit ces actions dans `_physics_process` et construit un `InputFrame` (direction, caméra, boutons, tick) envoyé via `MatchServer.submit_input` ; le contrôleur simulé ne lit jamais `Input` directement. Le remappage passe par `SettingsService` (ADR-0009) et réécrit l'`InputMap` ; un conflit propose d'échanger les touches. Les menus lisent les actions d'interface séparément (`ui_*`). La détection du type de périphérique utilise `InputEventMouse` / `InputEventKey` / `InputEventJoypadButton`, jamais l'identifiant de périphérique.

Mise en œuvre des offres en coop (plan multijoueur E05b, 2026-11-21, `src/core/settings_model.gd`) : `open_offer`
(C / LB, plus Souris 4 en liaison fixe), `offer_prev` / `offer_next` (molette / stick droit, plus ←/→ et croix ←/→
fixes), `offer_reroll` (R / croix ↑, maintien 0,5 s). Une action peut porter des liaisons fixes (`extra`, non
remappables, retirées si le joueur donne la même touche à une autre action) ; une action « contextuelle »
(`context: offer`, active seulement pendant une offre) peut partager sa liaison avec une action suspendue pendant
l'offre (`look_*`, la caméra au stick droit), jamais avec une autre (`SettingsModel.can_share`).

### Architecture Diagram
```
InputMap --> LocalInput (héros local) --InputFrame(tick)--> MatchServer.submit_input --> simulation 60 Hz
SettingsService <--> remappage --> InputMap
```

### Key Interfaces
`LocalInput.build_frame(tick) -> InputFrame` ; `InputRemapper.rebind(action, event)` ; `InputRemapper.swap(a, b)` ; `InputRemapper.reset()`.

### Implementation Guidelines
- Le contrôleur simulé ne doit jamais appeler `Input.*` (must never)
- Toute nouvelle action doit être déclarée dans la carte d'entrées et dans ce document (must)
- Ne jamais tester `event.device == 0` (must never)
- Le remappage est persistant via `SettingsService` (must)

## Alternatives Considered

### Alternative 1: Lire `Input` partout (actuel)
- **Pros**: Simple
- **Cons**: Incompatible avec le serveur qui fait autorité et la prédiction
- **Rejection Reason**: ADR-0006

### Alternative 2: Touches codées en dur
- **Pros**: Rien à faire
- **Cons**: Contraire au GDD (remappage dès le MVP)
- **Rejection Reason**: Exigence GDD

## Consequences

### Positive
- Simulation indépendante du périphérique
- Replays et tests faciles (on rejoue des `InputFrame`)

### Negative
- Un peu de câblage entre `LocalInput` et le serveur

### Neutral
- Le support manette reste partiel au MVP

## Risks
- Changement d'API d'entrées en 4.7 → vérifier le module `input.md` avant d'implémenter

## GDD Requirements Addressed

| GDD System | Requirement | How This ADR Addresses It |
|------------|-------------|--------------------------|
| controleur-du-heros.md | R7 remappage, R8 entrées horodatées | `LocalInput` et `InputFrame` |
| menus-et-hub.md | Remappage, échange en cas de conflit | `InputRemapper` |

## Performance Implications
- **CPU** : négligeable.
- **Network** : un `InputFrame` compact par tick et par client.

## Migration Plan
1. Déclarer toutes les actions dans la carte d'entrées. 2. Extraire la lecture d'entrées de `player.gd` vers `LocalInput`. 3. Ajouter le remappage dans les options.

**Rollback plan** : `LocalInput` peut appeler directement le contrôleur en solo.

## Validation Criteria
Test : un `InputFrame` rejoué donne la même trajectoire ; remapper `dash` persiste après redémarrage ; aucune occurrence de `Input.` hors `LocalInput`.

## Related
- design/gdd/controleur-du-heros.md
- design/gdd/menus-et-hub.md
- ADR-0006
- ADR-0009

## Implementation Status (2026-11-08)

Fait : `SettingsService` (autoload `Settings`) possède l'`InputMap` ; actions centralisées dans `src/core/settings_model.gd` (dont `interact` — F / bouton X — et `sheet` — Tab), remappage clavier-souris et manette avec échange en cas de conflit, persistance dans `user://settings.cfg`, écran d'options partagé (`options_menu.gd`). Le 2026-11-09 : `LocalInput` / `InputFrame` faits, le contrôleur ne lit plus `Input` (test de contrat). **Reste** : faire transiter les paquets par `MatchServer.submit_input` (avec le réseau) et le remappage des actions `ui_*`.
