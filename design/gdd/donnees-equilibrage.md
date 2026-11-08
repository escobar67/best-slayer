# Données d'équilibrage

> **Status**: Approved
> **Author**: Juan David + Claude (agents : systems-designer, qa-lead)
> **Last Updated**: 2026-11-07 (révision : poids entiers)
> **Last Verified**: 2026-11-07
> **Implements Pillar**: Pilier 2 — Le hasard au service du joueur (équilibrage rapide) ; soutient tous les piliers

## Summary

Les Données d'équilibrage rassemblent tous les nombres du jeu dans des fichiers JSON versionnés de `assets/data/`, décrits par un manifeste qui porte `data_version` et `content_hash`. Elles sont chargées une fois au démarrage, validées, en lecture seule, et identiques entre client et serveur.

> **Quick reference** — Layer: `Foundation` · Priority: `MVP` · Key deps: `Aucune (Fondation)`

## Overview

Les Données d'équilibrage sont la couche qui contient **tous les nombres qui règlent le jeu** — dégâts, PV,
recharges, poids de rareté, composition des vagues, courbe d'XP — sous forme de fichiers JSON dans
`assets/data/`, séparés du code. Le joueur ne voit jamais ce système directement : il en ressent l'effet à chaque
coup, chaque vague et chaque tirage d'objet. Il existe pour une raison simple : un créateur solo à 5 h/semaine
doit pouvoir rééquilibrer le jeu en modifiant un fichier texte, sans programmer ni risquer de casser le code, et,
en multijoueur, garantir que **tous les joueurs jouent avec exactement les mêmes règles**.

*(Framing : couche de données + impact joueur — choix recommandé pour la catégorie `Core`, mode guidé.
Pas d'ADR existante à citer.)*

## Player Fantasy

Système d'infrastructure : **pas de fantasme joueur direct**. Le joueur ressent ce qu'il permet — un jeu dont
l'équilibre évolue vite, des patchs fréquents, et en multijoueur la certitude que personne n'a des règles
différentes des siennes (équité, pilier 4).

*`creative-director` not consulted — Lean mode. Review manually before production.*

## Detailed Design

### Core Rules

1. **Toute valeur d'équilibrage vit dans `assets/data/`.** Aucun nombre de gameplay codé en dur dans `src/`, sauf
   les valeurs par défaut de secours (règle 7). Un fichier par domaine, nommé `[système]_[nom].json`
   (snake_case), conformément aux règles de données du kit.
2. **Chaque fichier déclare un `schema_version`** (entier) et respecte un **schéma** décrit dans ce GDD ou dans le
   GDD du système propriétaire : clés obligatoires, types, bornes min/max. Les clés en `snake_case`.
3. **Un manifeste `assets/data/data_manifest.json`** liste les fichiers chargés et porte la **`data_version`**
   (ex. `"0.1.0"`), incrémentée à chaque modification d'équilibrage publiée.
4. **Chargement unique au démarrage** : le chargeur lit le manifeste, charge et **valide** chaque fichier, puis
   calcule l'**empreinte de contenu** (`content_hash`, voir Formulas). Les systèmes consommateurs lisent ensuite
   les données en mémoire ; ils ne relisent jamais le disque eux-mêmes.
5. **Données en lecture seule à l'exécution.** Aucun système ne modifie une valeur chargée. Les modifications
   pendant une partie (objets, mutateurs, comeback…) passent par **Stats & modificateurs**, jamais par les données.
6. **Le serveur fait foi en multijoueur.** Un joueur ne peut rejoindre une partie que si son couple
   (`data_version`, `content_hash`) est identique à celui du serveur. Sinon : refus avec un message clair
   (« Version des données différente : mets le jeu à jour »).
7. **Erreurs jamais silencieuses.** Fichier manquant, JSON invalide ou valeur hors schéma :
   - l'erreur est journalisée avec le fichier, la clé et la valeur fautive ;
   - le système concerné utilise ses **valeurs par défaut de secours** (définies dans son code, documentées dans son GDD) ;
   - l'état passe en **Dégradé** : en build de développement, un bandeau d'alerte s'affiche ; dans tous les builds,
     une partie multijoueur est impossible en état Dégradé.
8. **Rechargement à chaud (développement uniquement).** Une commande de debug recharge les données ; les nouvelles
   valeurs s'appliquent au **prochain début de vague ou de partie**, jamais au milieu d'une action.
9. **Export.** Le preset d'export inclut le filtre `*.json`, sinon le jeu exporté n'embarque pas ses données.

### States and Transitions

| État | Description | Transitions |
|------|-------------|-------------|
| **Non chargé** | Démarrage du jeu | → Chargement (automatique au lancement) |
| **Chargement** | Lecture du manifeste, des fichiers, validation, calcul de l'empreinte | → Prêt (0 erreur) · → Dégradé (≥ 1 erreur) |
| **Prêt** | Toutes les données valides ; solo et multi autorisés | → Rechargement (commande de debug) |
| **Dégradé** | ≥ 1 fichier en erreur, valeurs de secours utilisées pour ces fichiers ; solo autorisé, **multi interdit** | → Rechargement (commande de debug) |
| **Rechargement** (dev) | Nouvelle lecture complète ; l'ancien jeu de données reste actif jusqu'à la fin | → Prêt · → Dégradé ; application au prochain début de vague/partie |

### Interactions with Other Systems

| Système | Ce qu'il lit / attend | Sens |
|---------|-----------------------|------|
| Stats & modificateurs (4) | Valeurs de base des stats (héros, ennemis) | Données → Stats |
| Gestion de partie (6) | Paramètres des modes ; `data_version` et `content_hash` pour l'en-tête de partie | Données → Partie |
| XP & niveaux (7) | Courbe d'XP, relances, choix par niveau, portée de ramassage | Données → XP |
| Objets & raretés (8) | Catalogue d'objets, raretés et poids, paramètres des effets, générateur d'Uniques | Données → Objets |
| Vagues & apparitions (11) | Composition des vagues, croissance des PV, rythme d'apparition | Données → Vagues |
| Profil & sauvegarde (21) | `data_version` enregistrée avec les statistiques (pour savoir sous quel équilibrage un record a été établi) | Données → Profil |
| Réseau multijoueur (22) | Couple (`data_version`, `content_hash`) comparé à la connexion | Données → Réseau |
| Tous les autres consommateurs | Leurs propres fichiers `[système]_[nom].json` | Données → Système |

Aucun système n'écrit dans les Données (règle 5).

## Formulas

*Proposées par `systems-designer` (mode lean), adoptées le 2026-11-07.*

**F1 — Empreinte de contenu (`content_hash`)** — hash des **octets bruts normalisés**, pas des données interprétées
(un hash « canonique » dépendrait de la façon dont la version de Godot formate les nombres, et `JSON.parse_string`
transforme `4` en `4.0`).

```
content_hash = SHA256( concat_{f ∈ sort(manifest.files)} ( f.path + "\n" + str(len(norm(f))) + "\n" + norm(f) ) )
norm(b)      = retirer le BOM UTF-8, puis remplacer CRLF et CR par LF
```

| Variable | Type | Plage | Description |
|---|---|---|---|
| `manifest.files` | Array[String] | 1–64 | Chemins `res://assets/data/*.json`, triés lexicographiquement |
| `norm(f)` | PackedByteArray | 0–1 Mo | Octets du fichier normalisés |
| `len(norm(f))` | int | ≥ 0 | Longueur, préfixée pour éviter les collisions entre concaténations |

Sortie : 64 caractères hexadécimaux minuscules. Implémentation Godot : `HashingContext` (`HASH_SHA256`), un
`update()` par segment, lecture par `FileAccess.get_file_as_bytes()` (jamais `get_file_as_string`), puis
`finish().hex_encode()`. Un simple changement d'espacement change l'empreinte : c'est voulu, cela force l'alignement
des versions.

**F2 — Validation d'un fichier** — un fichier est **valide** si et seulement si :
il existe ∧ son JSON se lit ∧ sa racine est un objet ∧ `schema_version` = version attendue ∧ toutes les clés
obligatoires sont présentes ∧ aucune clé inconnue ∧ chaque valeur a le type déclaré ∧ `min ≤ valeur ≤ max`
∧ les contrôles croisés du schéma passent (ex. `id` uniques, rareté existante, somme des poids > 0).

- Règle « entier » : `typeof(v) == TYPE_FLOAT and v == floorf(v) and absf(v) < 2^53` (le JSON de Godot lit tous les nombres en flottants).
- **Clé inconnue = erreur** (décision du 2026-11-07) : une faute de frappe dans une clé facultative (`helth_growth`) ferait sinon utiliser silencieusement la valeur par défaut — contraire à la règle 7.
- `erreurs = Σ fichiers invalides` ; `état = Prêt` si `erreurs == 0`, sinon `Dégradé`.

**F3 — Autorisation de rejoindre une partie**

```
join_ok = client.état == Prêt ∧ serveur.état == Prêt
        ∧ client.build_version == serveur.build_version
        ∧ client.data_version  == serveur.data_version
        ∧ client.content_hash  == serveur.content_hash
```

Sortie : booléen + motif de refus parmi `DEGRADED`, `BUILD`, `VERSION`, `HASH` (comparaisons de chaînes exactes).

## Edge Cases

| Cas | Résolution |
|---|---|
| Git convertit les fins de ligne en CRLF sous Windows | `norm()` dans F1 + `.gitattributes` : `*.json text eol=lf` |
| Un éditeur ajoute un BOM UTF-8 | Retiré par `norm()` avant le hash et avant la lecture |
| Clé en double dans un même objet JSON | Godot garde la dernière sans prévenir : un script de vérification (lint) la rejette avant publication |
| `1.5` là où un entier est attendu | Erreur F2 ; seuls les champs déclarés `float` acceptent des décimales. **Les poids de rareté sont des entiers** (révisé le 2026-11-07, conflit avec le GDD Hasard à graine F3 : tirage pondéré en entiers) |
| Tous les poids de rareté à 0, ou un poids négatif | Erreur F2 (contrôle croisé : chaque poids ≥ 0, somme > 0) |
| Tableau vide (`waves: []`) | Erreur F2 (le schéma impose au moins 1 élément) |
| `id` d'objet en double, ou rareté inexistante | Erreur F2 (contrôle croisé) |
| Fichier listé dans le manifeste mais absent | Erreur, état Dégradé, valeurs de secours pour ce domaine |
| Fichier présent mais absent du manifeste | Ignoré, avec un avertissement |
| Casse des chemins (Windows la tolère, l'export `.pck` non) | Noms de fichiers en minuscules imposés et vérifiés au chargement |
| Contenu modifié sans incrémenter `data_version` | Contrôle avant publication : si l'empreinte change, la version doit changer |
| Échec de lecture mis en cache (le code actuel cache `{}`) | Ne jamais mettre en cache un échec ; vider le cache à chaque rechargement |
| Rechargement à chaud pendant une session multijoueur | Commande désactivée tant qu'une session réseau est active |
| Serveur en état Dégradé | Ne peut pas héberger : F3 échoue des deux côtés |
| Fichiers placés dans `user://` (mods, triche) | Seul `res://` est lu ; l'empreinte protège le multijoueur |
| Fichiers actuels sans `schema_version` (`arena_waves`, `progression`) et `version` au lieu de `schema_version` (`loot_items`) | Migration avant la fin du MVP : `schema_version: 1` partout |

*Cas proposés par `systems-designer` (mode lean).*

## Dependencies

**Amont** : aucune (couche Fondation). Seule dépendance technique : le système de fichiers de Godot (`res://`) et
`HashingContext`.

**Aval** (contrats que ce système doit honorer) :

| Système | Interface attendue | Statut du GDD |
|---|---|---|
| Stats & modificateurs (4) | Lecture des valeurs de base par domaine et clé | Non conçu — provisoire |
| Gestion de partie (6) | `data_version`, `content_hash`, état (Prêt/Dégradé) | Non conçu — provisoire |
| XP & niveaux (7) | Fichier de progression | Non conçu — provisoire |
| Objets & raretés (8) | Fichier d'objets et raretés | Non conçu — provisoire |
| Vagues & apparitions (11) | Fichier des vagues | Non conçu — provisoire |
| Profil & sauvegarde (21) | `data_version` | Non conçu — provisoire |
| Réseau multijoueur (22) | F3 (`join_ok` + motif) | Non conçu — provisoire |

**Interface proposée (provisoire, à figer par ADR)** : `get_domain(nom) -> Dictionary` (lecture seule),
`get_state() -> Prêt | Dégradé`, `get_data_version() -> String`, `get_content_hash() -> String`,
signal `data_reloaded` (développement).

## Tuning Knobs

Ce système n'a pas de réglage de gameplay : il **transporte** ceux des autres. Ses seuls paramètres sont techniques :

| Paramètre | Valeur | Plage sûre | Effet |
|---|---|---|---|
| `data_version` (manifeste) | `"0.1.0"` | SemVer | Incrémentée à chaque équilibrage publié ; bloque les parties entre versions différentes |
| `schema_version` (par fichier) | `1` | ≥ 1 | Incrémentée quand la structure d'un fichier change ; impose une migration |
| Taille max d'un fichier | 1 Mo | 64 Ko – 4 Mo | Au-delà, refus de chargement (protection) |
| Nombre max de fichiers | 64 | 8 – 256 | Borne du manifeste |

*Dérivés de F1–F2 sans spécialiste (mode lean).*

## Visual/Audio Requirements

Aucun : système sans représentation visuelle ou sonore.

## Game Feel

Aucun ressenti direct. Effet indirect : des patchs d'équilibrage fréquents et sûrs.

## UI Requirements

- **Build de développement, état Dégradé** : bandeau d'alerte discret en haut de l'écran, avec le nombre de fichiers en erreur ; le détail est dans le journal.
- **Multijoueur, connexion refusée (F3)** : message clair selon le motif — `VERSION`/`HASH` : « Version des données différente : mets le jeu à jour » ; `BUILD` : « Version du jeu différente » ; `DEGRADED` : « Données du jeu endommagées : vérifie l'intégrité des fichiers ».
- **Rechargement à chaud** (dev) : notification « Données rechargées — appliquées à la prochaine vague ».

## Cross-References

- `design/gdd/game-concept.md` — piliers 2 et 4, contrainte multijoueur.
- `design/gdd/systems-index.md` — Note du directeur technique (point 4 : autorité réseau, N joueurs).
- `.claude/rules/data-files.md` — règles de données du kit (nommage, snake_case, schéma documenté).
- Code actuel : `src/core/game_data.gd` ; fichiers : `assets/data/loot_items.json`, `arena_waves.json`, `progression.json`.

## Acceptance Criteria

| # | Source | Critère (Étant donné / Quand / Alors) |
|---|---|---|
| CA-01 | R1, ADR-0001 | **Étant donné** une valeur modifiée dans un fichier JSON de `assets/data/`, **quand** le jeu redémarre, **alors** le comportement change sans toucher au code ; aucun nombre de gameplay n'est codé en dur dans `src/`. |
| CA-02 | R2, R3 | **Étant donné** un fichier sans `schema_version` ou absent du manifeste, **quand** le chargement démarre, **alors** l'erreur est explicite et l'état passe à Dégradé. |
| CA-03 | F1 | **Étant donné** deux copies de données identiques, **quand** `content_hash` est calculé, **alors** les empreintes sont égales ; une seule valeur différente donne une empreinte différente. |
| CA-04 | F2, R7 | **Étant donné** un fichier JSON invalide ou une valeur hors schéma, **quand** le chargement l'examine, **alors** il est refusé avec un message clair, jamais en silence. |
| CA-05 | R5 | **Étant donné** un dictionnaire renvoyé par `get_domain`, **quand** un système tente de le modifier, **alors** le test de lecture seule échoue. |
| CA-06 | F3, R6 | **Étant donné** un client dont `data_version` ou `content_hash` diffère du serveur, **quand** il tente de rejoindre, **alors** la connexion est refusée avec le motif. |
| CA-07 | R9 | **Étant donné** un export du jeu, **quand** il est lancé, **alors** les fichiers `*.json` sont embarqués et chargés. |

## Open Questions

1. Renommer `progression.json` selon la règle `[système]_[nom].json` (ex. `progression_xp.json`) — à faire avec le GDD XP & niveaux.
2. Où vivent les schémas : dans chaque GDD propriétaire (proposé) ou dans un fichier de schéma central ?
3. Modes personnalisés en multijoueur (serveur qui envoie ses propres réglages) : écartés pour l'instant, à rouvrir avec Sessions & classement (32).
