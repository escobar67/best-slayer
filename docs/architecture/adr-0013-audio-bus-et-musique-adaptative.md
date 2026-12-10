# ADR-0013: Audio : bus, effets sonores et musique adaptative

## Status

Proposed

> **Who may move this to `Accepted`: the user, or `technical-director` on the
> user's explicit confirmation. No other agent, and no skill on its own.**
> Rédigé le 2026-11-08 en session autonome ; décrit ce qui est **déjà implémenté** (`audio_service.gd`, `music_service.gd`, `music_model.gd`).

## Date

2026-11-08

## Last Verified

2026-11-08

## Decision Makers

Juan David (auteur) + Claude

## Summary

L'audio est purement de la présentation. Quatre bus (`Master`, `Musique`, `Effets`, `Interface`), un service d'effets piloté par les données (`AudioService`, ADR-0002) et un service de musique adaptative (`MusicService`) dont la décision est une fonction pure (`MusicModel`) : 3 couches synchronisées par thème (arène, un thème par boss).

## Engine Compatibility

| Field | Value |
|-------|-------|
| **Engine** | Godot 4.7 (GDScript) |
| **Domain** | Audio |
| **Layer** | Presentation |
| **Knowledge Risk** | LOW (`AudioStreamPlayer`, `AudioServer`, `AudioStreamWAV` stables) |
| **References Consulted** | `docs/engine-reference/godot/modules/audio.md` |
| **Post-Cutoff APIs Used** | Aucune |
| **Verification Required** | Boucle sans clic (`loop_end` des WAV) et synchronisation des 3 couches sous Windows ; passage à l'OGG en streaming pour la musique finale |

## ADR Dependencies

| Field | Value |
|-------|-------|
| **Depends On** | ADR-0001, ADR-0002, ADR-0005, ADR-0012 |
| **Enables** | Épopée Sons & musique |
| **Blocks** | Aucune |
| **Ordering Note** | Écrit après l'implémentation provisoire ; comble la lacune « musique adaptative » de la revue d'architecture. |

## Context

### Problem Statement
Le GDD Sons & musique exige des effets à voix limitées, des volumes réglables par bus et une musique à 3 couches suivant l'intensité, un thème par boss. Aucun ADR ne figeait l'architecture ni les règles de déterminisme.

### Current State
`AudioService` (effets, 48 voix, 4 instances par son), `MusicService` (autoload `Music`), `SettingsService` (volumes linéaires 0–1 par bus, `user://settings.cfg`).

### Constraints
- ADR-0006 : aucun audio dans la simulation ; le serveur n'a pas d'audio (headless).
- ADR-0007 : le hasard audio (hauteur, volume) vient de `Rng.cosmetic()`, jamais d'un flux de jeu.
- ADR-0012 : 48 voix maximum, mémoire audio dans le budget.

### Requirements
- Réglage de volume par bus, persistant
- Musique qui suit l'état de la partie sans coupure
- Remplaçable par les vrais assets sans toucher au code

## Decision

1. **Bus** : `Master` ← `Musique`, `Effets`, `Interface` (créés à l'exécution par `AudioService` s'ils manquent, volumes de base dans `audio.json`). Les réglages joueur sont linéaires (0–1) et appliqués par `Settings.apply_audio()` ; 0 = muet.
2. **Effets** : événements nommés (`audio.json`) → fichier, volume, bus, priorité ; limite de voix globale (48) et par son (4) ; la priorité 1 (télégraphes) n'est jamais coupée.
3. **Musique** : `MusicModel.targets(phase, ennemis, boss_id, héros_mort)` renvoie `{theme, layers[3]}` (fonction pure, testée). `MusicService` lit l'état (MatchServer, groupes `enemy`/`boss`) et fait tendre les volumes des couches vers la cible (montée 0,8/s, descente 0,5/s) ; au changement de thème, l'ancien thème retombe pendant que le nouveau monte (fondu enchaîné).
4. **Thèmes** : `arena` et `boss_<id>` ; fichiers `assets/audio/music/<thème>_<couche>.wav` (0 ambiance, 1 tension, 2 combat). Les couches d'un thème démarrent ensemble (même instant) et bouclent à durée égale pour rester synchronisées.
5. **Menus et hub** : thème `arena`, couche d'ambiance seule (0,8).
6. **Mise en pause** : `MusicService` est en `PROCESS_MODE_ALWAYS` ; la pause ne coupe pas la musique ; l'écran d'amélioration peut abaisser la couche de combat (réglage futur).
7. **Formats** : plus aucune boucle générée (retirées le 2026-12-10, retour de Juan David) ; la musique finale sera en OGG Vorbis en streaming (les couches restent de durée identique).
8. **Son 3D** : les effets sont non spatialisés au MVP ; la spatialisation (`AudioStreamPlayer3D`) est une extension, limitée par le même plafond de voix.

### Architecture Diagram
```
MatchServer / groupes --> MusicService --MusicModel(pure)--> volumes de 3 couches par thème --> bus Musique
Événements de jeu --> AudioService (audio.json) --> bus Effets / Interface
SettingsService --> volumes linéaires par bus --> AudioServer
```

### Key Interfaces
`Audio.play(event)` ; `Music.set_target(theme, layers)` ; `MusicModel.targets(...)`, `MusicModel.step_volume(...)` ; `Settings.set_audio(bus, linéaire)`.

### Implementation Guidelines
- Aucune logique de jeu ne lit l'audio (must never).
- Le hasard audio passe par `Rng.cosmetic()` (must).
- Toute nouvelle musique respecte `<thème>_<couche>` et la durée commune des couches (must).
- Les fichiers `.import` restent versionnés avec les WAV (should).

### Amendement du 2026-11-12 (epic Sons & musique, stories 001 à 005)
- **Bus** : définis dans `res://default_bus_layout.tres` (généré par `tools/audio/make_bus_layout.gd`) : Master ← Musique,
  Effets, **Voix**, Interface ; limiteur (`AudioEffectHardLimiter`) sur Master ; passe-bas sur Musique activé seulement
  en pause. La création à l'exécution reste un repli. Les compensations `audio.json → buses` s'appliquent au volume des
  sons (elles étaient écrasées par `Settings.apply_audio()`).
- **Voix** : décisions dans le modèle pur `src/core/audio_voice_model.gd` (limites, vol de voix, variantes, anti-doublon,
  atténuation F2, ducking).
- **Musique** : `MusicModel.targets(phase, intensité, boss_id, héros_mort)` — l'intensité suit la formule F1 du GDD
  (lissée sur 2 s) au lieu du seul nombre d'ennemis ; couches par seuils 0,35 / 0,7 ; fondus 1,5 s (couche) et 2 s
  (thème). Fichiers `<thème>_<couche>.ogg|wav`, repli sur une piste unique `<thème>.ogg|wav`, puis sur l'arène.
- **Ducking** : un événement marqué `duck` (`true` ou `"boss"`) baisse musique et P4 de `duck_db` (−4 dB) pendant sa durée.
- Le point 8 (« effets non spatialisés ») est dépassé : les effets ont un panoramique 3D et une atténuation F2 calculée.

## Alternatives Considered

### Alternative 1: Une piste de musique par état
- **Pros**: Simple, aucun risque de désynchronisation
- **Cons**: Transitions abruptes ; pas de montée d'intensité
- **Rejection Reason**: Le GDD impose 3 couches suivant l'intensité

### Alternative 2: `AudioStreamInteractive` / `AudioStreamSynchronized`
- **Pros**: Synchronisation native
- **Cons**: API à vérifier en 4.7, moins testable sans moteur
- **Rejection Reason**: Non retenu pour l'instant ; réévaluer si la dérive entre couches est audible (voir Risks)

## Consequences

### Positive
- La décision musicale est testée sans moteur audio
- Remplacer les WAV provisoires ne demande aucun changement de code

### Negative
- 3 lecteurs par thème actif (12 fichiers au total) → mémoire à surveiller

### Neutral
- Le serveur dédié n'instancie ni `AudioService` ni `MusicService`

## Risks
- Dérive de synchronisation entre couches si une boucle n'a pas exactement la même durée → vérifier les longueurs à l'import (test `music_model_test.gd` vérifie l'existence des fichiers).
- Mémoire : 12 WAV de 440 Ko provisoires ; l'OGG final réduira cela.

## GDD Requirements Addressed

| GDD System | Requirement | How This ADR Addresses It |
|------------|-------------|--------------------------|
| sons-et-musique.md | TR-sons-002 musique adaptative à 3 couches | `MusicModel` + `MusicService` |
| sons-et-musique.md | Volume par bus, limite de voix | Bus + `AudioService` |
| menus-et-hub.md | Options audio persistantes | `Settings.apply_audio()` |

## Performance Implications
- **CPU** : négligeable (3 à 6 lecteurs actifs).
- **Memory** : ~5 Mo provisoires ; cible OGG < 40 Mo.
- **Network** : aucun.

## Migration Plan
1. Remplacer les WAV provisoires (direction artistique). 2. Passer en OGG streaming. 3. Ajouter la spatialisation des effets si le budget de voix le permet.

**Rollback plan** : `Music.enabled = false` coupe la musique sans toucher aux effets.

## Validation Criteria
`tests/unit/audio/music_model_test.gd` vert ; fichiers de tous les thèmes présents ; aucune mention de `AudioStreamPlayer` dans `src/gameplay/` (lint à ajouter).

## Related
- design/gdd/sons-et-musique.md
- ADR-0002, ADR-0007, ADR-0012
