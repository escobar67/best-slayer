# ADR-0009: Sauvegarde : profil, options et suspension en fichiers séparés à écriture atomique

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

La progression ne doit jamais être corrompue par un plantage. Décision : trois fichiers séparés dans `user://` (`profile.json`, `settings.cfg`, `suspend.json`), écriture atomique avec trois sauvegardes de secours, migrations de schéma en chaîne, marqueur de partie en cours (abandon = défaite) et instantané de suspension incluant l'état des flux de hasard.

## Engine Compatibility

| Field | Value |
|-------|-------|
| **Engine** | Godot 4.7 (GDScript) |
| **Domain** | Core |
| **Layer** | Core |
| **Knowledge Risk** | LOW (FileAccess, DirAccess, ConfigFile stables) ; MEDIUM pour le renommage atomique sous Windows |
| **References Consulted** | `docs/engine-reference/godot/current-best-practices.md` |
| **Post-Cutoff APIs Used** | Aucune connue |
| **Verification Required** | `DirAccess.rename` remplace-t-il un fichier existant sous Windows en 4.7 ? Sinon supprimer la cible juste avant. Test sur le PC cible. |

> **Note**: Godot 4.7 est postérieur à la date de connaissance du modèle (VERSION.md) : toute API citée doit être
> vérifiée dans la documentation 4.7 avant implémentation.

## ADR Dependencies

| Field | Value |
|-------|-------|
| **Depends On** | ADR-0001, ADR-0007 |
| **Enables** | ADR-0011 (suspension), épopées Profil, Menus et hub |
| **Blocks** | Épopées Profil & sauvegarde, Menus & hub |
| **Ordering Note** | Écrit après la revue d'architecture du 2026-11-08 pour combler une lacune Core. |

## Context

### Problem Statement
Le GDD Profil & sauvegarde impose écriture atomique, secours, migrations, reprise après plantage et suspension solo.

### Current State
Aucune persistance entre parties n'est implémentée.

### Constraints
- Un profil par PC, local au MVP (serveur à l'Alpha)
- Pas de dépendance externe

### Requirements
- Aucun fichier à moitié écrit
- Une option cassée n'abîme pas la progression
- Quitter sans suspendre compte comme une défaite

## Decision

`ProfileService` (autoload) gère `user://profile.json` (JSON avec `schema_version`, `profile_id`, `saved_at`, `data_version`, déblocages, stats, historique, `checksum`). Écriture : `profile.json.tmp` → relecture et validation → décalage des secours `.bak1` à `.bak3` → renommage. Lecture : `profile.json`, puis `.bak1` à `.bak3` ; si aucun n'est valide, copie en `profile.corrupt-<date>.json` et profil neuf. Chaque version de schéma a une migration `vN→vN+1` appliquée en chaîne ; un schéma plus récent est ouvert en lecture seule. `SettingsService` gère `user://settings.cfg` (`ConfigFile`, clé invalide = valeur par défaut). `SuspendService` écrit `suspend.json` (instantané : graine, `Rng.snapshot()`, état de partie, héros, `data_version`, `content_hash`) uniquement entre deux vagues en solo ; il est effacé avant la reprise. Un marqueur `match_in_progress` écrit en Préparation et effacé en fin de partie permet de compter un abandon comme défaite au lancement suivant. Aucune écriture à chaque image.

### Architecture Diagram
```
Fin de partie / déblocage / options --> ProfileService.save(reason) --> .tmp --> validation --> rotation .bak --> profile.json
Menu pause (entre deux vagues) --> SuspendService.suspend(snapshot) --> suspend.json
Démarrage : marqueur sans suspend.json --> défaite (abandon)
```

### Key Interfaces
`ProfileService.load()`, `save(reason)`, `record_match(stats)`, `record_abandon(marker)`, `unlock(id)`, `is_unlocked(id)` ; `SettingsService.get(key)`, `set(key, value)`, `apply()` ; `SuspendService.can_suspend()`, `suspend(snapshot)`, `resume() -> snapshot` ; signaux `profile_loaded`, `save_failed(reason)`.

### Implementation Guidelines
- Toute écriture du profil passe par la séquence atomique (must)
- Ne jamais écrire le profil à chaque image (must never)
- Ne jamais écraser un profil d'un schéma plus récent (must never)
- Effacer `suspend.json` avant la reprise de la partie (must)
- Le multijoueur n'enregistre rien au MVP (must)

## Alternatives Considered

### Alternative 1: Un seul fichier pour tout
- **Pros**: Simple
- **Cons**: Une option cassée peut abîmer la progression
- **Rejection Reason**: Contraire au GDD

### Alternative 2: Resources Godot (.tres) pour le profil
- **Pros**: Typées
- **Cons**: Chargement de scripts depuis `user://` risqué, migrations plus difficiles
- **Rejection Reason**: JSON plus sûr et plus lisible

## Consequences

### Positive
- Résistant aux plantages
- Migrations testables
- Reprise de partie solo

### Negative
- Rotation des secours à tester sous Windows

### Neutral
- Steam Cloud et fusion serveur relèvent d'une décision ultérieure (Alpha)

## Risks
- Renommage non atomique sous Windows → vérification obligatoire, secours conservés
- Disque plein → `save_failed` et ancien fichier conservé

## GDD Requirements Addressed

| GDD System | Requirement | How This ADR Addresses It |
|------------|-------------|--------------------------|
| profil-et-sauvegarde.md | Règles 1 à 14, états | Implémentation directe |
| hasard-a-graine.md | F4 état des flux dans la suspension | Instantané via `Rng.snapshot()` |
| menus-et-hub.md | Options persistées | `SettingsService` |

## Performance Implications
- **CPU** : écriture ponctuelle, < 50 ms.
- **Memory** : < 1 Mo.
- **Load Time** : lecture au démarrage, négligeable.

## Migration Plan
1. Créer les trois services. 2. Brancher `match_ended`, déblocage et fermeture des options. 3. Ajouter le marqueur de partie en cours.

**Rollback plan** : désactiver la suspension sans toucher au profil.

## Validation Criteria
Tests : plantage simulé pendant l'écriture (secours utilisé), migration v1→v2, abandon détecté au lancement, reprise puis plantage = défaite, schéma plus récent en lecture seule.

## Précisions du 2026-11-22 (parties en réseau, plan multijoueur E27) — décision Q7 A, décision 9 de `technique.md`

> Le solo ne change pas : une seule écriture du profil à `match_ended` (`record_match`), marqueur d'abandon,
> suspension.

- **Chaque poste garde les gains de méta de SON joueur** (PM, objectifs, rang, déblocages). Rien n'est écrit dans les
  statistiques ni l'historique solo (GDD Profil R8, R13).
- **Fin de chaque vague** : la progression du joueur (`MatchServer.meta_run` : vague, plus longue série, boss, ses
  éliminations, ses dégâts, son niveau, son héros) est notée dans `multi_run.json`, à côté du profil, par écriture
  atomique (`.tmp` puis renommage). L'hôte la calcule pour chaque invité et la lui envoie une fois par vague
  (`remote_slot_state > run`).
- **Fin de partie** : `ProfileService.record_multi(résultat, mesures)` applique les gains UNE fois (identifiant de
  partie gardé dans `last_multi_match_id`), puis efface `multi_run.json`.
  - L'hôte qui abandonne, part ou plante : défaite pour l'invité, gains gardés.
  - Le joueur qui quitte lui-même : « abandoned », aucun gain (comme en solo).
- **Jeu coupé** (plantage, processus tué, coupure de courant) : au lancement suivant, `multi_run.json` est appliqué en
  défaite. Les objectifs atteints jusqu'à la dernière vague comptent.
- Tests : `tests/unit/profile/profile_multi_meta_test.gd`, `tests/integration/net/net_replication_test.gd`.

## Related
- design/gdd/profil-et-sauvegarde.md
- ADR-0001
- ADR-0007
- ADR-0011
