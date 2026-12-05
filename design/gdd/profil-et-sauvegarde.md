---
status: designed
source: (aucun code — système nouveau)
date: 2026-11-08
verified-by: Juan David
---

# Profil & sauvegarde

> **Status**: Approved
> **Author**: Juan David + Claude (mode lean)
> **Last Updated**: 2026-11-08
> **Last Verified**: 2026-11-08
> **Implements Pillar**: Pilier 4 — Le skill décide (aucune puissance persistante, seulement des traces) ; confort du joueur

## Summary

Profil & sauvegarde garde ce qui survit entre les parties : déblocages, cosmétiques, statistiques, historique et options.
Un seul profil par PC, stocké en local au MVP (rang et déblocages passeront côté serveur à l'Alpha). Les écritures sont
atomiques avec 3 sauvegardes de secours. Une partie solo peut être **suspendue entre deux vagues** et reprise plus tard ;
quitter ou planter sans suspendre compte comme une **défaite**.

## Overview

Le système possède trois fichiers dans `user://` : `profile.json` (progression hors partie), `settings.cfg` (options et
touches) et `suspend.json` (partie solo suspendue, au plus une). Il ne stocke **aucune puissance** : rien de ce qu'il
contient ne modifie les stats d'un héros en partie. Il écoute `match_ended(stats)` de Gestion de partie pour mettre à jour
les statistiques, et fournit aux menus du hub la liste des héros et cosmétiques débloqués.

## Player Fantasy

« Mes parties laissent une trace. » Le joueur retrouve ses records, son historique et ses réglages à chaque lancement,
sans jamais perdre son profil à cause d'un crash. Il peut arrêter une partie solo le soir et la finir le lendemain, sans
pouvoir tricher en rechargeant.

## Detailed Design

### Core Rules

1. **Un seul profil par PC** (et par compte Steam plus tard). Il est créé au premier lancement avec un `profile_id` (UUID).
2. **Trois fichiers séparés** dans `user://` : `profile.json`, `settings.cfg`, `suspend.json`. Une option cassée ne peut
   pas abîmer la progression, et inversement.
3. **Contenu du profil** : `schema_version`, `profile_id`, `created_at`, `saved_at`, `data_version` de la dernière
   écriture, `unlocks` (héros), `cosmetics`, `titles`, `stats` (globales et par héros), `history` (20 dernières parties),
   `checksum`. Aucun objet, niveau ou bonus de partie.
4. **Moments d'écriture** (jamais à chaque image) : fin de partie (une seule fois par `match_ended`), déblocage,
   fermeture du menu d'options (pour `settings.cfg`), suspension, abandon détecté au démarrage.
5. **Écriture atomique** : écrire `profile.json.tmp` → vérifier qu'il se relit → décaler les secours
   (`.bak2`→`.bak3`, `.bak1`→`.bak2`, actuel→`.bak1`) → renommer le `.tmp` en `profile.json`.
6. **Lecture robuste** : essayer `profile.json`, puis `.bak1`, `.bak2`, `.bak3`. Le premier valide gagne. Si aucun n'est
   valide : copier le fichier abîmé en `profile.corrupt-<date>.json` et créer un profil neuf avec un message clair.
7. **Versions** : chaque version de schéma a une migration `vN → vN+1` appliquée en chaîne au chargement. Un profil
   d'une version **plus récente** que le jeu est ouvert en **lecture seule** et n'est jamais écrasé.
8. **Partie en cours** : au passage en *Préparation*, on écrit un marqueur `match_in_progress` (graine, mode, héros,
   horodatage). Il est effacé en *Terminée* ou à la suspension.
9. **Abandon = défaite** : au démarrage, si le marqueur existe sans `suspend.json` valide, la partie est enregistrée comme
   **défaite (abandon)** dans les stats et l'historique, puis le marqueur est effacé.
10. **Suspendre (solo uniquement)** : l'option « Suspendre et quitter » du menu pause n'est active qu'**entre deux
    vagues** (pause de 8 s ou préparation de 5 s). Au milieu d'une vague, elle est grisée avec « Disponible à la fin
    de la vague ». Le jeu se met en pause dès l'ouverture du menu.
11. **Reprendre** : le hub propose « Reprendre la partie ». Au chargement, `suspend.json` est **effacé avant** que la
    partie reprenne : un crash ou un abandon après la reprise compte comme une défaite (règle 9).
12. **Une seule partie suspendue** : lancer une nouvelle partie alors qu'une partie est suspendue demande confirmation
    (« La partie suspendue sera comptée comme une défaite »).
13. **Coop et PVP** : pas de suspension. Au MVP, rien n'est enregistré pour le multijoueur. À l'Alpha, le **serveur**
    devient la référence pour le rang, les déblocages et les stats PVP ; le profil local n'en garde qu'une copie.
14. **Options** (`settings.cfg`, `ConfigFile` de Godot) : volumes, vidéo, sensibilité de la souris, inversion de l'axe Y,
    touches remappées, langue. Une clé inconnue ou invalide reprend sa valeur par défaut sans bloquer le reste.

### States and Transitions

| État | Entrée | Sortie |
|---|---|---|
| *Non chargé* | lancement du jeu | lecture terminée → *Prêt* ou *Lecture seule* |
| *Prêt* | profil valide chargé ou créé | une écriture commence → *Écriture* |
| *Écriture* | un des moments de la règle 4 | succès → *Prêt* ; échec → *Prêt* + alerte, ancien fichier gardé |
| *Lecture seule* | schéma plus récent que le jeu | aucune (redémarrer avec un jeu à jour) |

Partie solo : *Aucune* → *En cours* (marqueur) → *Suspendue* (`suspend.json`) → *Reprise* (fichier effacé) → *En cours*
… → *Terminée* (marqueur effacé). *En cours* + fermeture sans suspension → *Abandon* (détecté au lancement suivant).

### Interactions with Other Systems

| Système | Ce qui passe | Sens |
|---|---|---|
| Données d'équilibrage (1) | `data_version`, `content_hash` stockés avec chaque partie et dans la suspension | Données → Profil |
| Gestion de partie (6) | `match_ended(stats)` ; marqueur d'entrée/sortie ; état d'un point de reprise | Partie ↔ Profil |
| Hasard à graine (2) | État de chaque flux sauvegardé dans la suspension, restauré tel quel | Hasard ↔ Profil |
| Contrôleur du héros (3) | Touches remappées lues au démarrage | Profil → Contrôleur |
| Objets, XP, Stats (8, 7, 4) | Objets, niveau, XP, relances et sources de modificateurs du héros, **seulement** dans `suspend.json` | Partie → Profil |
| Méta-progression (18) | Lit et écrit `unlocks`, `cosmetics`, `titles` | Méta ↔ Profil |
| Menus & hub (27) | Liste des héros débloqués, stats, bouton « Reprendre », options | Profil → Menus |
| Sessions & classement (32) | À l'Alpha : rang et stats PVP fournis par le serveur | Serveur → Profil |

## Formulas

**F1 — Somme de contrôle** (détecte un fichier abîmé, ce n'est pas un anti-triche) :
`checksum = sha256(JSON canonique du profil sans le champ checksum)`. Valide ⇔ le JSON se lit ∧ `schema_version` ≤
version du jeu ∧ `checksum` recalculé = `checksum` stocké.

**F2 — Rotation des secours** : à chaque écriture réussie, `bak_k ← bak_(k-1)` pour k = 3..2, `bak_1 ← actuel`.
On garde au plus `backup_count = 3` secours : au pire, on perd les 3 dernières écritures, jamais tout le profil.

**F3 — Statistiques** (mises à jour à chaque `match_ended`, puis à chaque abandon) :
- `played += 1` ; `won`, `lost` ou `abandoned += 1` selon le résultat (un abandon compte aussi dans `lost`) ;
- `win_rate = won / played` (affiché, jamais stocké) ;
- `best_time = min(durée)` sur les **victoires** seulement ; `best_level = max(niveau final)` ;
- `kills`, `damage_dealt`, `time_played` : sommes ;
- `history` : ajout en tête, on garde les `history_size = 20` dernières (graine, mode, héros, résultat, durée, `data_version`).

**F4 — Point de reprise** : `suspend.json` contient l'en-tête de partie (graine, mode, héros, `data_version`,
`content_hash`), l'horloge, l'indice de la **prochaine** vague, et pour le héros : PV, niveau, XP, objets, relances,
réapparitions restantes et l'état de chaque flux de hasard. Les bonus actifs et la série de kills sont **remis à zéro**.
Reprise possible ⇔ checksum valide ∧ `data_version` et `content_hash` égaux à ceux du jeu.

## Edge Cases

- **Disque plein ou écriture refusée** : le `.tmp` échoue, l'ancien fichier reste intact ; message « Sauvegarde
  impossible » ; nouvel essai au prochain moment d'écriture.
- **Crash pendant le renommage** : au pire, `profile.json` manque → la lecture prend `.bak1` (règle 6).
- **Deux instances du jeu** : un fichier verrou `user://profile.lock` ; la seconde instance ouvre le profil en lecture seule.
- **Mise à jour du jeu entre suspension et reprise** : `data_version` différente → reprise impossible, la partie est
  comptée comme défaite avec un message explicatif. (Question ouverte : garder une reprise compatible entre versions mineures.)
- **`suspend.json` modifié à la main** : checksum faux → défaite (abandon). Ce n'est pas une sécurité forte ; le solo
  n'a pas d'enjeu de classement.
- **Horloge du PC modifiée** : seules les durées comptent pour les stats ; `saved_at` sert juste à départager les secours.
- **Profil plus récent que le jeu** (retour à une ancienne version) : lecture seule, aucune écriture (règle 7).
- **Plantage pendant une offre d'objet entre deux vagues** : pas de suspension → défaite (règle 9).
- **Écarts avec le code actuel** : aucun profil, aucune option sauvegardée ; les touches sont codées en dur dans `player.gd`.

## Dependencies

**Amont (GDD écrits)** : Données d'équilibrage (1), Gestion de partie (6), Hasard à graine (2).
**Aval** : Méta-progression (18), Menus & hub (27), Sessions & classement (32), Contrôleur (3, touches) — provisoires.

**Interface proposée (provisoire, à figer par ADR)** : autoload `ProfileService` (`load()`, `save(reason)`,
`record_match(stats)`, `record_abandon(marker)`, `unlock(id)`, `is_unlocked(id)`) ; autoload `SettingsService`
(`get(key)`, `set(key, value)`, `apply()`) ; `SuspendService` (`can_suspend()`, `suspend(snapshot)`, `resume() -> snapshot`) ;
signaux `profile_loaded`, `save_failed(reason)`.

## Tuning Knobs

| Réglage | Valeur | Effet |
|---|---|---|
| `backup_count` | 3 | Nombre de secours gardés |
| `history_size` | 20 | Parties gardées dans l'historique |
| Moments de suspension | entre deux vagues | Équilibre confort / anti-rechargement |
| Abandon | compte comme défaite | Dissuade de quitter une partie mal engagée |

## Visual/Audio Requirements

- Petite icône de sauvegarde (coin de l'écran, 1 s) à chaque écriture réussie ; jamais de gel de l'image.
- Message clair et non technique en cas d'échec ou de profil restauré depuis un secours.

## Game Feel

Invisible quand tout va bien. Les écritures se font hors de la boucle de jeu (pendant les écrans de fin, menus ou
pauses) : aucune saccade en combat.

## UI Requirements

- Hub : « Reprendre la partie » (avec héros, vague, durée) quand une suspension existe ; écran Statistiques et Historique.
- Menu pause solo : « Suspendre et quitter », grisé en pleine vague avec l'explication.
- Confirmation avant d'écraser une partie suspendue.

## Cross-References

`design/gdd/gestion-de-partie.md` (fin de partie, ordre des états), `design/gdd/hasard-a-graine.md` (flux restaurables),
`design/gdd/donnees-equilibrage.md` (`data_version`), `design/gdd/controleur-du-heros.md` (CA-12, touches conservées).

## Acceptance Criteria

*Rédigés en mode lean. Tests dans `tests/unit/profile/` et `tests/integration/profile/`.*

| # | Couvre | Critère (**Étant donné** / **Quand** / **Alors**) | Type de test |
|---|---|---|---|
| CA-01 | R1, R3 | **Étant donné** aucun fichier, **quand** le jeu démarre, **alors** un profil est créé avec un UUID, `schema_version` actuel et stats à 0. | Logique — `test_profile_create.gd` |
| CA-02 | R5, F2 | **Étant donné** 4 écritures successives, **quand** on liste `user://`, **alors** il existe `profile.json` + `.bak1..3` ; `.bak3` correspond à la 1ʳᵉ écriture. | Logique — `test_backup_rotation.gd` |
| CA-03 | R6, F1 | **Étant donné** `profile.json` tronqué, **quand** le jeu démarre, **alors** `.bak1` est chargé ; si tous sont abîmés, un `profile.corrupt-*.json` est créé et un profil neuf ouvert avec un message. | Logique — `test_profile_recovery.gd` |
| CA-04 | R7 | **Étant donné** un profil v1, **quand** le jeu en v3 le charge, **alors** les migrations v1→v2→v3 s'appliquent et aucune donnée connue n'est perdue ; un profil v4 est ouvert en lecture seule et jamais écrit. | Logique — `test_profile_migration.gd` |
| CA-05 | R4, F3 | **Étant donné** une victoire en 24:10, niveau 18, **quand** `match_ended` est reçu deux fois, **alors** `played` augmente de 1, `best_time` = 24:10 si meilleur, l'historique gagne une seule entrée. | Logique — `test_record_match.gd` |
| CA-06 | F3 | **Étant donné** 25 parties enregistrées, **quand** on lit l'historique, **alors** il contient les 20 dernières, la plus récente en tête. | Logique — `test_history_cap.gd` |
| CA-07 | R8, R9 | **Étant donné** une partie solo en cours, **quand** le processus est tué puis relancé, **alors** une défaite (abandon) est enregistrée une seule fois et le marqueur est effacé. | Intégration — `test_abandon.gd` |
| CA-08 | R10 | **Étant donné** une vague en cours, **quand** on ouvre le menu pause, **alors** « Suspendre » est grisé ; pendant la pause entre vagues, il est actif. | Intégration — `test_suspend_window.gd` |
| CA-09 | R11, F4 | **Étant donné** une suspension après la vague 6 (niveau 9, 4 objets, 2 relances, 1 réapparition), **quand** on reprend, **alors** la vague 7 démarre avec exactement cet état, `suspend.json` n'existe plus, et la vague 7 est identique à celle d'une partie non suspendue de même graine. | Intégration — `test_suspend_resume.gd` |
| CA-10 | R11, R9 | **Étant donné** une partie reprise, **quand** le jeu plante, **alors** au relancement elle compte comme défaite et ne peut plus être reprise. | Intégration — `test_resume_crash.gd` |
| CA-11 | F4 | **Étant donné** un `suspend.json` modifié à la main ou d'une autre `data_version`, **quand** on tente de reprendre, **alors** la reprise est refusée avec un message et une défaite est enregistrée. | Logique — `test_suspend_invalid.gd` |
| CA-12 | R14 | **Étant donné** `settings.cfg` avec une clé de volume invalide, **quand** le jeu démarre, **alors** ce volume reprend sa valeur par défaut et les touches remappées restent actives. | Logique — `test_settings_load.gd` |
| CA-13 | Edge (disque) | **Étant donné** une écriture qui échoue, **quand** on relit, **alors** l'ancien profil est intact et `save_failed` a été émis. | Logique — `test_save_failure.gd` |
| CA-14 | Game Feel | **Étant donné** une écriture de profil, **quand** elle a lieu, **alors** elle n'arrive jamais pendant une vague active et dure < 50 ms sur la machine cible. | Intégration — mesure de performance |

**Classement** : 9 **Logique** et 5 **Intégration**, tous bloquants pour le MVP. Le côté serveur (règle 13) sera testé à l'Alpha.

## Open Questions

1. Garder une reprise possible après une **petite** mise à jour (même `content_hash` des données de vagues) ?
2. Steam Cloud : synchroniser `profile.json` et `settings.cfg` (Auto-Cloud) ; en cas de conflit, garder le `saved_at`
   le plus récent et l'autre en secours — à confirmer quand le modèle Steam (payant ou F2P) sera décidé.
3. À l'Alpha : comment fusionner les déblocages gagnés hors ligne avec le profil serveur (tout garder, ou le serveur décide ?).
