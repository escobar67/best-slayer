# Hasard à graine (RNG)

> **Status**: Approved
> **Author**: Juan David + Claude (agents : systems-designer, qa-lead)
> **Last Updated**: 2026-11-07
> **Last Verified**: 2026-11-07
> **Implements Pillar**: Pilier 2 — Le hasard au service du joueur ; Pilier 4 — Le skill décide (équité en multijoueur)

## Summary

Le Hasard à graine est la source unique de tout l'aléatoire de gameplay : une graine maître par partie, déclinée en
flux indépendants (arène, vagues, IA, boss, butin de chaque joueur…). Il rend chaque partie différente tout en permettant
de rejouer exactement le même monde et les mêmes objets proposés avec un code de seed, et garantit qu'en multijoueur
seul le serveur tire le hasard.

> **Quick reference** — Layer: `Foundation` · Priority: `MVP` · Key deps: `None` (cohérence avec Données d'équilibrage)

## Overview

Le Hasard à graine est la **source unique de tout l'aléatoire de gameplay** de Best Slayer : forme de l'arène,
composition et position des vagues, comportements ennemis, boss, mutateurs, événements, objets proposés, coups
critiques. Chaque partie part d'une **graine maître** ; de cette graine naissent des **flux indépendants**, un par
système (et un par joueur pour le butin). Le joueur ne voit pas ce système, mais il en vit les effets : chaque partie
est différente, et pourtant une même graine partagée entre amis reproduit **le même monde et les mêmes objets
proposés** à choix identiques. Il existe pour trois raisons : permettre la seed partageable (défis, comparaisons),
garantir l'équité et la synchronisation en multijoueur (le serveur seul tire le hasard), et rendre chaque bug de
hasard reproductible.

*(Framing : couche technique + impact joueur — recommandé pour la catégorie `Core`, mode guidé. Pas d'ADR existante.)*

## Player Fantasy

Système d'infrastructure, mais avec un effet ressenti : **« le hasard est juste »**. Chaque partie surprend ; une seed
partagée permet de dire « essaie de battre mon score sur cette graine » ; en multijoueur, personne ne reçoit un
tirage différent parce que son ordinateur a calculé autrement.

*`creative-director` not consulted — Lean mode. Review manually before production.*

## Detailed Design

### Core Rules

1. **Une graine maître par partie** : entier non signé 64 bits. Générée aléatoirement par le système d'exploitation au
   lancement de la partie, **sauf** si le joueur en fournit une (code de seed). En multijoueur, c'est le **serveur** qui
   la génère ou la reçoit.
2. **Flux nommés et indépendants.** Chaque consommateur demande un flux par son nom ; la graine du flux est dérivée
   de (graine maître, nom du flux, emplacement du joueur le cas échéant). Liste initiale :
   `arena`, `waves`, `spawns`, `enemy_ai`, `boss`, `mutators`, `events`, `combat`, `rift`, `loot:<slot>`, `loot_reroll:<slot>`, `uniques:<slot>`, `drops:<slot>`
   (`loot_reroll` ajouté par le GDD Objets & raretés : relances et remplacements, pour que le moment d'une relance ne change pas les offres déjà tirées).
   (`drops` ajouté par le GDD Monnaies & matériaux : ressources lâchées par les ennemis, pour qu'un ennemi tué ne décale pas les offres d'objets du flux `loot`).
   (`merchant:<slot>` ajouté par le plan multijoueur E06b : étal du Marchand Louche propre à chaque joueur en coop ; le
   solo tire toujours son étal dans `events`).
   Un tirage ajouté ou retiré dans un flux **ne décale jamais** les autres.
3. **Le butin est par joueur.** `loot:<slot>` et `uniques:<slot>` sont propres à chaque emplacement de joueur
   (1 à 10), indexés par emplacement — jamais par identifiant réseau — pour qu'une seed reproduise les mêmes offres.
4. **Aucun hasard global dans le code de gameplay.** `randf()`, `randi()`, `Array.shuffle()` et
   `Array.pick_random()` sont interdits hors du cosmétique ; les flux fournissent leurs équivalents (nombre flottant,
   entier dans un intervalle, choix dans une liste, mélange, choix pondéré).
5. **Le cosmétique a son propre hasard, non semé.** Décalage des chiffres de dégâts, tremblement de caméra, phase
   d'animation des gemmes, particules : générateur local, jamais synchronisé, sans aucun effet sur le gameplay.
6. **Périmètre de reproduction d'une seed** : même graine + même `data_version` et `content_hash` (GDD Données
   d'équilibrage) + mêmes choix du joueur ⇒ même arène, mêmes vagues, mutateurs, événements et boss, **mêmes objets
   proposés**. Les relances (touche R) tirent dans le flux `loot_reroll:<slot>` du joueur : relancer fait avancer la séquence
   de façon reproductible. Ce qui dépend du temps réel et des actions du joueur (moment exact d'un tir ennemi,
   critiques déclenchés par ses coups) n'est pas garanti identique.
7. **Le serveur fait foi en multijoueur.** Le serveur détient tous les flux de gameplay ; les clients reçoivent les
   **résultats** (objets proposés, positions d'apparition, critiques…), jamais la graine des flux, et ne tirent aucun
   hasard de gameplay. Un client ne peut donc ni prédire ni modifier un tirage.
8. **Code de seed partageable.** La graine maître s'affiche sous forme de code lisible (voir Formulas) dans le menu
   pause et l'écran de fin de partie, et peut être saisie au lancement d'une partie. *(Implémentation complète : Alpha ;
   le format est fixé dès maintenant.)*
9. **État sauvegardable.** L'état de chaque flux peut être sauvegardé et restauré (préparation de replays et de
   reprises de partie ; aucune fonctionnalité de sauvegarde en cours de partie n'est prévue au MVP).

### States and Transitions

| État | Description | Transitions |
|------|-------------|-------------|
| **Inactif** | Hors partie (menus, hub) ; seul le hasard cosmétique fonctionne | → Semé (début de partie) |
| **Semé** | Graine maître fixée, flux créés à la demande, tirages en cours | → Inactif (fin de partie : flux détruits) |

Les flux sont créés **paresseusement** (au premier appel) mais leur graine ne dépend que du nom et de l'emplacement,
jamais de l'ordre de création.

### Interactions with Other Systems

| Système | Flux utilisé(s) | Rôle |
|---------|-----------------|------|
| Gestion de partie (6) | — | Fixe la graine maître au début de partie, la détruit à la fin, l'affiche (code de seed) |
| Objets & raretés (8) | `loot:<slot>`, `uniques:<slot>` | Tirage des offres, relances, génération des Uniques |
| Monnaies & matériaux (20) | `drops:<slot>` | Drops de matériaux des ennemis, Élites et boss (F2) |
| Combat & dégâts (5) | `combat` | Coups critiques et autres jets de combat (serveur) |
| IA ennemie (10) | `enemy_ai` | Variations de comportement (direction d'esquive, délais) |
| Vagues & apparitions (11) | `waves`, `spawns` | Ordre des ennemis, positions d'apparition |
| Boss scriptés / adaptatifs (12, 13) | `boss` | Variantes de phases et d'attaques |
| Mutateurs (14), Événements (15) | `mutators`, `events` | Sélection et paramètres |
| La Faille (15, 2026-11-15) | `rift` | Ouverture de la Faille et place du portail |
| Arène procédurale (16) | `arena` | Génération de l'arène |
| Réseau multijoueur (22) | — | Serveur seul détenteur des flux ; diffuse les résultats |
| Feedback & juice (24) | hasard cosmétique | Jitter visuel, jamais semé |
| Données d'équilibrage (1) | — | Ses `data_version` et `content_hash` font partie du périmètre de reproduction |

## Formulas

*Proposées par `systems-designer` (mode lean), adoptées le 2026-11-07. Les trois choix techniques signalés
(SHA-256 plutôt qu'un hachage fait main, caractère de contrôle par hachage, flux Uniques dérivé du nom + emplacement)
sont retenus.*

**F1 — Graine d'un flux**

```
stream_seed = decode_s64( SHA256( "BSRNG1" ‖ u64le(master) ‖ utf8(stream_name) ‖ u8(slot) ), 0 )
```

| Variable | Type | Plage | Description |
|---|---|---|---|
| `master` | entier (motif 64 bits) | 0 … 2⁶⁴−1 | Graine maître de la partie |
| `stream_name` | String | liste fermée (règle 2) | Nom du flux **sans** `:<slot>` (ex. `loot`, `uniques`) |
| `slot` | entier | 0 = aucun, 1 … 10 | Emplacement du joueur |

Sortie : entier signé 64 bits, assigné à `RandomNumberGenerator.seed`. SHA-256 (`HashingContext`) est stable entre
machines et versions, contrairement à `String.hash()` (32 bits, implémentation libre). Assigner `.seed` réinitialise
l'état : pour reprendre un flux, sauvegarder `.state`. Le générateur de Godot et `randi_range()` pouvant changer entre
versions, les primitives (F3) n'utilisent que `randi()` (32 bits), et un **test de vecteurs de référence** verrouille
les résultats.

**F2 — Code de seed partageable** : `BS-XXXXX-XXXXX-XXXC`

- 13 caractères en base32 de Crockford (65 bits, bit haut à 0) + 1 caractère de contrôle `C = SHA256(u64le(master))[0] >> 3`.
- Le contrôle détecte environ 97 % des fautes de frappe.
- Saisie tolérante : majuscules, `-` et espaces ignorés, `O`→`0`, `I`/`L`→`1`, `U` refusé.
- Sortie : 19 caractères affichés (`BS-` + 5 + `-` + 5 + `-` + 4) ; conversion sans perte dans les deux sens.

**F3 — Primitives de tirage** (toutes sur un flux, jamais sur le hasard global)

| Primitive | Formule | Sortie |
|---|---|---|
| Entier inclusif `int_range(lo, hi)` | si `n = 1`, renvoyer `lo` sans consommer de tirage ; sinon `n = hi−lo+1` (1 ≤ n ≤ 2³²) ; `limit = 2³² − (2³² mod n)` ; retirer `r = randi()` tant que `r ≥ limit` ; renvoyer `lo + r mod n` (sans biais de modulo) | [lo, hi] |
| Flottant | `randi() / 4294967296.0` | [0, 1) |
| Choix uniforme | `arr[int_range(0, size−1)]` | un élément |
| Choix pondéré | poids **entiers** ≥ 0, éléments **triés par `id`** ; `W = Σw` ; `r = int_range(0, W−1)` ; premier élément dont le cumul dépasse `r` | un élément de poids > 0 |
| Mélange (Fisher–Yates) | pour `i` de n−1 à 1 : `j = int_range(0, i)`, échanger `arr[i]` et `arr[j]` | permutation |

## Edge Cases

| Cas | Résolution |
|---|---|
| Graine maître = 0 | Valide (absorbée par SHA-256) ; ne jamais traiter 0 comme « pas de graine » |
| Emplacement qui change à la reconnexion | L'emplacement est attribué à l'entrée en partie et réservé jusqu'à la fin ; retrouvé par compte, jamais par identifiant réseau |
| Ordre des relances modifié dans le code | Changement qui casse les seeds : nouvelle `data_version` / version de build |
| Nouvel objet ajouté aux données | Décale les tirages pondérés ; `content_hash` change, la seed est déclarée « autre version » — attendu |
| Poids flottants (`unique: 1.5` actuellement) | **Poids entiers obligatoires** ; rejet au chargement sinon (voir conflit résolu dans Cross-References) |
| Ordre du pool de tirage | Toujours trié par `id` avant de tirer, jamais l'ordre JSON ou d'insertion |
| Mélange d'un tableau de 0 ou 1 élément | Aucun tirage consommé, tableau renvoyé tel quel |
| Choix dans un pool vide ou de poids total 0 | Renvoie « rien » sans consommer ; l'appelant gère ; avertissement de données si W = 0 |
| `lo > hi` ou `n > 2³²` | Assertion en développement, erreur en release |
| Faute de frappe sur un nom de flux | Noms définis comme constantes d'un registre ; nom inconnu = erreur, jamais de création silencieuse |
| Code cosmétique qui utiliserait un flux de gameplay | Service cosmétique séparé ; un lint interdit `randf`/`shuffle`/`pick_random` hors des fichiers cosmétiques listés |
| Hasard lié à la cadence d'images (IA, délais) | Tirer à l'événement, jamais à chaque image |
| Saisie de la graine 2⁶⁴−1 | Conversion non signée par décalages masqués ; couverte par les vecteurs de référence |
| Code de seed saisi avec une faute | Le caractère de contrôle échoue : message « Code de seed invalide » |

*Cas proposés par `systems-designer` (mode lean).*

## Dependencies

**Amont** : aucune (Fondation). Techniques : `RandomNumberGenerator` et `HashingContext` de Godot.
**Lien de cohérence** : Données d'équilibrage (1) — `data_version` et `content_hash` délimitent la reproductibilité d'une seed.

**Aval** (tous provisoires, aucun GDD encore) : Gestion de partie (6), Combat (5), Objets (8), IA ennemie (10),
Vagues (11), Boss (12, 13), Mutateurs (14), Événements (15), Arène (16), Réseau (22), Feedback (24, cosmétique).

**Interface proposée (provisoire, à figer par ADR)** : `begin_match(master_seed)`, `end_match()`,
`stream(name, slot := 0) -> GameRng` (avec `int_range`, `float01`, `pick`, `pick_weighted`, `shuffle`,
`get_state`/`set_state`), `cosmetic() -> RandomNumberGenerator`, `master_seed_code() -> String`,
`parse_seed_code(code) -> int | erreur`.

## Tuning Knobs

Pas de réglage de gameplay : le système applique les poids et bornes fournis par les autres. Paramètres techniques :

| Paramètre | Valeur | Effet |
|---|---|---|
| Préfixe de dérivation `"BSRNG1"` | fixe | Changer de préfixe = toutes les seeds changent (version du format) |
| Nombre d'emplacements joueurs | 10 | Couvre le 5v5 |
| Liste des flux | règle 2 | Ajouter un flux ne casse aucune seed existante ; en renommer un, si |
| Préfixe du code de seed | `BS-` | Affichage uniquement |

## Visual/Audio Requirements

Aucun, hormis l'affichage du code de seed (voir UI Requirements).

## Game Feel

Effet indirect : « le hasard est juste » — surprise à chaque partie, mais aucune impression de tirage truqué entre joueurs.

## UI Requirements

- **Menu pause et écran de fin de partie** : afficher le code de seed (`BS-XXXXX-XXXXX-XXXC`) avec un bouton « Copier ».
- **Lancement de partie** (Alpha) : champ « Code de seed (facultatif) » ; message « Code de seed invalide » si le contrôle échoue.
- **Écran de fin** : mention « Seed jouée avec les données v`data_version` » pour expliquer qu'une seed ne se rejoue à l'identique qu'avec la même version.

## Cross-References

- `design/gdd/game-concept.md` — piliers 2 et 4, seed partageable.
- `design/gdd/donnees-equilibrage.md` — `data_version`, `content_hash`, règle « le serveur fait foi ».
- `design/gdd/systems-index.md` — Note du directeur technique (point 5 : service RNG à graine).
- **Conflit résolu (2026-11-07)** : le GDD Données d'équilibrage autorisait des poids de rareté décimaux ; le tirage pondéré
  (F3) exige des **entiers**. Décision : poids entiers (×10 : commun 550, rare 280, super rare 100, épique 50, légendaire 20,
  unique 15) ; le GDD Données d'équilibrage est mis à jour en conséquence.
- Code actuel concerné (18 tirages globaux) : `item_database.gd`, `wave_manager.gd`, `enemy_ranged.gd`, `player.gd` (critique), et cosmétique : `fx.gd`, `player.gd` (caméra), `xp_gem.gd`.

## Acceptance Criteria

*Rédigés par `qa-lead` (mode lean). Tests unitaires dans `tests/unit/rng/` (gdUnit4), fichiers de test dans `tests/unit/rng/fixtures/`.*

| # | Couvre | Critère | Type de test |
|---|---|---|---|
| CA-01 | F1, graine 0 et 2⁶⁴−1 | **Étant donné** `golden_f1.json` (triplets `master`, `stream_name`, `slot` → `stream_seed` attendu), calculé par une implémentation de référence indépendante (Python `hashlib`), avec `master` = 0, 1, 2⁶³, 2⁶⁴−1 et `slot` = 0, 1, 10, **Quand** on calcule F1 sous Godot, **Alors** chaque `stream_seed` est identique bit à bit, et la graine 0 donne un flux valide. | gdUnit4 unitaire |
| CA-02 | F3, règle 4 | **Étant donné** `golden_f3.json` (graine de flux fixe, 16 premiers `randi()`, sorties attendues de `int_range`, `float01`, `pick`, `pick_weighted`, `shuffle`), **Quand** la suite tourne sur la version de Godot du projet, **Alors** toutes les sorties correspondent exactement. **Et** `int_range(lo, hi)` reste dans [lo, hi] pour n = 1, 3 et 2³², `float01` reste dans [0, 1), et sur 300 000 tirages de `int_range(0, 2)` aucune classe ne s'écarte de plus de 1 % de 1/3. À relancer à chaque montée de version de Godot. | gdUnit4 unitaire |
| CA-03 | Règle 2, création paresseuse | **Étant donné** une graine maître fixe, **Quand** on ajoute 50 tirages dans `waves` avant de tirer dans `arena`, et qu'on crée les flux dans l'ordre inverse, **Alors** la séquence d'`arena` (et de chaque autre flux) est identique au scénario de base. | gdUnit4 unitaire |
| CA-04 | Règle 3, reconnexion | **Étant donné** une partie à 4 joueurs, **Quand** le joueur de l'emplacement 3 se déconnecte puis revient avec un autre identifiant réseau, **Alors** il retrouve l'emplacement 3 et la suite de son flux `loot:3`. **Et** `loot:3` ≠ `loot:4` pour une même graine, mais `loot:3` est identique d'une partie à l'autre avec cette graine. | Intégration (headless) |
| CA-05 | Règles 1 et 6, relances | **Étant donné** deux parties headless avec la même graine, les mêmes `data_version` et `content_hash`, et le même script de choix (dont 3 relances aux vagues 2 et 5), **Quand** on compare les journaux de tirage, **Alors** arène, vagues, mutateurs, événements, boss et **toutes les offres d'objets, relances comprises,** sont identiques. **Et** si `content_hash` diffère, la seed est signalée « autre version ». **Et** deux parties sans code de seed reçoivent des graines maîtres différentes. | Intégration (headless) |
| CA-06 | Règle 7 | **Étant donné** un serveur et 2 clients en local, avec un compteur d'appels de tirage par pair, **Quand** on joue 3 vagues avec offres et critiques, **Alors** les clients font **0** tirage de gameplay. **Et** aucun message répliqué ne contient de graine de flux, d'état ni la graine maître : seuls les résultats circulent. | Intégration (playtest documenté tant que le harnais réseau n'existe pas) |
| CA-07 | Règles 4 et 5, cosmétique | **Étant donné** le lint RNG et un fichier piège `fixtures/lint_violation_sample.gd`, **Quand** il analyse `res://`, **Alors** il **échoue** sur tout `randf`, `randi`, `randf_range`, `randi_range`, `randomize`, `shuffle` ou `pick_random` hors de la liste blanche cosmétique, et détecte le fichier piège. **Et** `cosmetic()` renvoie une instance distincte dont les tirages ne font avancer aucun flux de gameplay. | gdUnit4 unitaire (+ étape CI) |
| CA-08 | F2, règle 8 | **Étant donné** `seed_codes.json` (0, 1, 2⁶³, 2⁶⁴−1 et 1 000 graines fixes), **Quand** on enchaîne `master_seed_code()` puis `parse_seed_code()`, **Alors** on retrouve exactement la graine d'origine. **Et** le code respecte `^BS-[0-9A-HJKMNP-TV-Z]{5}-[0-9A-HJKMNP-TV-Z]{5}-[0-9A-HJKMNP-TV-Z]{4}$` (19 caractères), premier caractère ≤ `F`. **Et** la saisie en minuscules, avec espaces, `O`, `I` ou `L` est acceptée ; `U` ou un premier caractère > `F` est **refusé**. | gdUnit4 unitaire |
| CA-09 | F2 (contrôle), faute de frappe | **Étant donné** 100 codes valides, **Quand** on applique toutes les substitutions d'un seul caractère (13 positions × 31 valeurs), **Alors** au moins 95 % sont rejetées. **Et** toute modification du seul caractère de contrôle est rejetée. **Et** un rejet renvoie « Code de seed invalide », sans plantage. | gdUnit4 unitaire |
| CA-10 | F3 (pondéré), ordre du pool, poids entiers | **Étant donné** `weighted_pools.json` (raretés 550/280/100/50/20/15), **Quand** on tire avec la même graine sur ce pool fourni dans 5 ordres différents, **Alors** les résultats sont identiques (tri par `id`). **Et** un élément de poids 0 n'est jamais tiré sur 100 000 essais. **Et** un fichier de données contenant `unique: 1.5` est **rejeté au chargement**. | gdUnit4 unitaire |
| CA-11 | Pool vide, W = 0, mélange 0/1, n = 1, `lo > hi` | **Étant donné** un flux dont on sauvegarde l'état, **Quand** on appelle `pick([])`, `pick_weighted` avec W = 0, `shuffle` sur 0 ou 1 élément, ou `int_range(4, 4)`, **Alors** l'appel renvoie « rien », le tableau tel quel ou `4`, **sans consommer de tirage** (état identique). **Et** W = 0 émet un avertissement de données. **Et** `int_range(5, 2)` déclenche une assertion en développement. | gdUnit4 unitaire |
| CA-12 | Règle 9 | **Étant donné** un flux après 37 tirages, **Quand** on fait `get_state()`, 20 tirages, `set_state()`, puis à nouveau 20 tirages, **Alors** les deux séries sont identiques. **Et** réassigner la graine réinitialise la séquence. | gdUnit4 unitaire |
| CA-13 | Règle 2 (registre), états | **Étant donné** le registre des noms de flux, **Quand** on demande `stream("wavs")`, ou `stream("arena")` hors partie ou après `end_match()`, **Alors** on obtient une erreur explicite, sans flux créé en silence. **Et** `begin_match(0)` passe à l'état Semé. | gdUnit4 unitaire |
| CA-14 | Règle 8, UI | **Étant donné** une partie en cours puis terminée, **Quand** on ouvre le menu pause puis l'écran de fin, **Alors** le code de seed s'affiche, « Copier » le place dans le presse-papiers, et l'écran de fin affiche « Seed jouée avec les données v`data_version` ». | Manuel (capture dans `production/qa/evidence/`) |

**Classement** : CA-01 à 03 et CA-07 à 13 = **Logic** (bloquant) ; CA-04 à 06 = **Integration** (bloquant, test
headless ou playtest documenté) ; CA-14 = **UI** (capture d'écran) ; passage des poids en entiers = **Config/Data**
(consultatif, couvert aussi par CA-10).

## Open Questions

1. Faut-il stocker dans le profil les seeds des meilleures parties (classement par seed) ? À voir avec Sessions & classement (32).
2. Le flux `combat` en multijoueur : un seul flux serveur partagé, ou un par joueur (`combat:<slot>`) pour isoler les critiques de chacun ? À trancher dans le GDD Combat.
3. Évolution du générateur de Godot (`randi()`, PCG32) : si une mise à jour le modifie, changer de préfixe (`BSRNG2`) et de `data_version`, ou réimplémenter un générateur propre au projet ? À trancher par ADR (`technical-director`).
4. Mode « défi » avec seed imposée à tous : relève de Gestion de partie (6) et Sessions & classement (32).
