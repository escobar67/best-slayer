---
status: draft
source: assets/data/*.json, src/gameplay/ (lecture seule), GDD vagues-et-apparitions, boss-scriptes, boss-adaptatifs, xp-et-niveaux, gestion-de-partie, ia-ennemie, objets-et-raretes, monnaies-et-materiaux, heros-et-competences, feedback-et-juice ; ADR-0012, ADR-0015
date: 2026-11-21
verified-by: —
---

# Multijoueur PVE (coop 2 à 4 joueurs)

> **Status**: Draft — conception de nuit du 2026-11-21, à valider par Juan David
> **Author**: Claude (rôles : systems-designer, economy-designer, game-designer)
> **Palier**: Alpha (Arène – Coop, GDD Gestion de partie R2)
> **Last Updated**: 2026-11-22 (lot d'équilibrage coop et solo : recommandations 1, 3 à 10, 12, 13 codées, voir A6)
> **Implements Pillar**: Pilier 4 — Le skill décide, pas le temps de jeu ; Pilier 1 — Facile à prendre en main,
> difficile à maîtriser (lisibilité à plusieurs) ; Pilier 2 — Le hasard au service du joueur

**Légende utilisée partout** : **(code)** = ce que fait le jeu aujourd'hui ; **(GDD)** = règle déjà écrite dans un
autre GDD ; **(proposition)** = nouveauté de ce document, à valider. ⚠ = le code et un GDD ne disent pas la même chose
et l'écart change le résultat.

**Petit lexique** :
- **N** : nombre de héros de la partie (1 à 4). **DPS** : dégâts par seconde. **EHP** (PV effectifs) : PV × (1 + armure/100), c'est-à-dire ce qu'un héros encaisse en dégâts physiques.
- **M(N)** : multiplicateur du nombre d'ennemis ; **H(N)** : multiplicateur des PV des ennemis (proposition) ; **k** et **s** : part de PV et de seuil de déséquilibre ajoutée au boss par héros en plus.
- **u₁, u₂** : part du temps où un héros frappe le boss (u₁ s'il est visé, u₂ sinon). **L(N)** : charge par joueur, M × H / N (1 = autant de PV à abattre qu'en solo).
- **Build moyen / moyen réel / optimisé** : les trois façons de choisir ses objets simulées dans l'Analyse chiffrée.
- **Stèle** : marque laissée au sol par un héros mort, sur laquelle un allié peut le relever (proposition).

## Summary

La coop de Best Slayer met 2 à 4 héros dans la même arène, sans pause ni ralenti pour personne. Ce document reprend les
règles coop éparpillées dans les GDD, les chiffre avec les données réelles et propose ce qui manque : une mise à
l'échelle des vagues et des boss qui reste juste quand quatre builds forts s'additionnent, une réanimation par un allié,
des rôles qui se complètent et des règles de lisibilité. Il commence par un diagnostic chiffré du problème signalé par
Juan David : **« dans certaines parties, les personnages deviennent très forts très vite »**. Ce problème existe déjà en
solo. La coop l'aggrave.

## Overview

En coop, le serveur (l'hôte) simule la partie à 60 Hz (ADR-0006, ADR-0015). Le nombre de héros `N` agit sur cinq
leviers :

- le **nombre d'ennemis** : `M(N)` (GDD, code) ;
- les **PV des boss** et leur **seuil de déséquilibre** (GDD, code) ;
- la **valeur des gemmes d'XP**, divisée par `M(N)` (GDD, code) ;
- le **butin individuel** (GDD, code) ;
- la **réapparition**, avec un délai et sans vies (GDD seulement ⚠ : le code applique les 2 vies partagées du solo, voir « Mort, réanimation et défaite »).

Ce GDD ajoute (proposition) :

- des PV ennemis par joueur ;
- des attaques de boss pensées pour plusieurs joueurs ;
- une réanimation par un allié ;
- l'or divisé comme l'XP, et une forge par joueur (aujourd'hui, la forge est réservée au solo) ;
- des synergies entre héros ;
- des couleurs par joueur.

Il propose aussi, **pour le solo comme pour la coop**, des rendements décroissants sur les statistiques qui font
exploser la puissance. Les valeurs vivent dans `assets/data/` (`arena_waves.json`, `bosses.json`, `progression.json`,
`currencies.json`, `loot_items.json`, `stats.json`).

## Player Fantasy

« On est quatre, ça explose de partout, et pourtant je comprends tout ce qui se passe. » Chaque joueur sent son build
grandir, et le groupe sent qu'il vaut plus que quatre solos côte à côte. Brèche encaisse devant, Sévère nettoie, Demain-9
achève les Élites, le Fantassin tient le milieu. Un coéquipier tombe : on va le relever sous les tirs, et c'est un moment
fort. Le boss oblige à se séparer puis à se regrouper. Personne ne gagne en restant dans un coin, et personne n'attend
pendant qu'un autre choisit son objet.

## Analyse chiffrée

### Hypothèses du modèle

Scripts de calcul (Python, lisent `assets/data/` sans rien modifier) : `tools/balance/multijoueur/pve/`
(`sim.py` = modèle commun ; `run_curves.py`, `boss.py`, `ttk_enemy.py`, `lotA.py`… = tableaux de ce document).
Lancement : `python3 tools/balance/multijoueur/pve/run_curves.py`.

- **Rotation de DPS** : le modèle de `tests/balance/boss_ttk_test.gd`, généralisé aux quatre héros. Il compte le combo
  (durées en ticks réduites par la vitesse d'attaque), la compétence, le critique moyen et les effets `finisher_blast` et
  `overcharge_chain`. L'ultime, l'écho de dash, les soins et le recul sont ignorés.
- **Formules du code** : `StatBlock` (flat, puis add, puis mult ; recharges bornées à [0,3 ; 2,0]), offres
  (`LootOffer` : rareté, affinité, carte de kit 30 %), transformations et Éveil, Unique simplifié (6 à 8 points, stat
  principale en couche mult).
- **Niveau selon la minute** : la table F2 du GDD XP (niveaux 5, 10, 15 et 20 à 2,4, 8,3, 15,3 et 22,7 min).
- **Offres hors niveau** : Failles (règles de `arena_waves.json > rift` simulées : environ 4,5 Failles avant 21 min),
  Autels (environ 2 avant 20 min), boss.
- **Forge** : achetée au mieux avec l'or et la ferrite simulés.
- **Marchand** : ignoré.
- **Moyenne** sur 40 graines.
- **Données** : celles des fichiers JSON. ⚠ Le combo du Fantassin vaut 10 / 10 / **34** dans `fantassin.json`, mais
  10 / 10 / 22 dans le GDD Héros, et le recul vaut 4 / 4 / **14** dans les données contre 4 / 4 / 12 dans le GDD. Les données ont été utilisées.

**Trois builds** :

| Build | Choix des objets | Offres prises |
|---|---|---|
| **Moyen (modèle du test)** | 1 fois sur 2 la carte la plus offensive, sinon la première | niveaux + boss, ni Faille, ni Autel, ni forge |
| **Moyen réel** | idem | + Failles + forge |
| **Optimisé** | la carte qui maximise `EHP^0,4 × DPS^0,6` (F1 du GDD Héros), 3 relances | + Failles + Autels (−10 % PV) + forge |

Scripts Python de la session (hors dépôt, à ranger dans `tools/balance/` si besoin).

### A1. Courbes de puissance par héros (solo)

DPS sur cible unique, puis PV effectifs (`EHP = PV × (1 + armure/100)`). Au niveau 1 : Fantassin 59 DPS / 110 EHP,
Brèche 63 / 218, Sévère 78 / 83, Demain-9 76 / 76.

| Héros | Build | 5 min | 10 min | 15 min | 20 min | 25 min |
|---|---|---|---|---|---|---|
| Fantassin | Moyen (test) | 118 / 154 | 196 / 192 | 351 / 257 | 516 / 296 | 786 / 352 |
| | Moyen réel | 170 / 152 | 390 / 208 | 797 / 315 | 1 626 / 382 | 2 270 / 396 |
| | Optimisé | 209 / 284 | 618 / 519 | 1 280 / 796 | 2 635 / 1 006 | 3 683 / 1 199 |
| Brèche | Moyen (test) | 129 / 359 | 200 / 482 | 373 / 593 | 527 / 689 | 844 / 792 |
| | Moyen réel | 176 / 423 | 369 / 593 | 832 / 748 | 1 581 / 818 | 2 124 / 1 013 |
| | Optimisé | 214 / 560 | 581 / 909 | 1 284 / 1 219 | 2 623 / 1 439 | 3 917 / 1 682 |
| Sévère | Moyen (test) | 168 / 114 | 276 / 138 | 516 / 163 | 871 / 173 | 1 470 / 211 |
| | Moyen réel | 232 / 115 | 557 / 150 | 1 409 / 181 | 2 600 / 211 | 4 189 / 235 |
| | Optimisé | 276 / 185 | 862 / 349 | 2 123 / 441 | 4 685 / 665 | 6 580 / 712 |
| Demain-9 | Moyen (test) | 211 / 98 | 360 / 118 | 715 / 129 | 1 063 / 150 | 1 607 / 183 |
| | Moyen réel | 263 / 105 | 667 / 124 | 1 601 / 156 | 3 049 / 176 | 3 943 / 231 |
| | Optimisé | 336 / 166 | 1 086 / 307 | 2 422 / 404 | 5 671 / 663 | 8 769 / 629 |

**Ce que montre le tableau** :

- **Le build moyen du test est le plus faible des trois.** À 20 min, le moyen réel fait 3 fois son DPS, l'optimisé 5 fois,
  avec 3 fois plus de PV effectifs. Le test d'équilibrage des boss ne voit donc pas la partie réelle.
- **La chance pèse lourd.** Le 10 % des parties « moyen réel » les plus chanceuses atteint 1,7 à 1,8 fois la moyenne à
  20 min (Fantassin 2 856, Demain-9 5 368). C'est exactement « certaines parties ».
- **Les héros s'écartent en fin de partie** (la règle R7 du GDD Héros n'est vérifiée qu'au niveau 1). À 20 min, en
  build moyen du test, Demain-9 fait 2 fois le DPS du Fantassin et Sévère 1,7 fois.

### A2. D'où vient l'explosion

**Les grandes valeurs de stats du build optimisé à 20 min**, Fantassin (moyen du test entre parenthèses) :

| Stat | Optimisé | Moyen (test) |
|---|---|---|
| Dégâts | ×3,72 | ×2,00 |
| Vitesse d'attaque | ×2,86 | ×1,89 |
| Dégâts de compétence | ×6,03 | ×2,49 |
| Recharge de la lame | 1,46 s au lieu de 4 s | 2,03 s |
| Critique | ×1,27 | ×1,13 |
| Objets / transformations | 25 / 4,3 | 18 / 3,1 |

**Poids de chaque axe** : DPS du build divisé par le DPS du même build privé de cet axe (20 min).

| Axe | Fantassin moy. réel | Fantassin opt. | Brèche opt. | Sévère opt. | Demain-9 opt. |
|---|---|---|---|---|---|
| Dégâts (`damage_mult`) | ×2,77 | ×3,72 | ×3,47 | ×3,72 | ×4,11 |
| Vitesse d'attaque | ×1,49 | ×1,62 | ×1,76 | ×1,27 | ×1,70 |
| Dégâts de compétence | ×1,80 | ×1,84 | ×1,48 | ×2,64 | ×1,88 |
| Recharge de compétence | ×1,57 | ×1,54 | ×1,37 | ×1,96 | ×1,57 |
| Critique | ×1,17 | ×1,27 | ×1,22 | ×1,26 | ×1,63 |
| Finisher explosif (empilé) | ×1,17 | ×1,22 | ×1,22 | ×1,09 | ×1,24 |
| Gant de surcharge (empilé) | ×1,10 | ×1,12 | ×1,12 | ×1,05 | ×1,16 |

**Sept axes se multiplient.** Chaque stat est additive en elle-même (couche `add` : deux « +20 % » font +40 %), mais les
stats se multiplient entre elles : le DPS vaut à peu près dégâts × vitesse × compétence ÷ recharge × critique × effets.
Un build qui pousse 4 ou 5 axes à ×1,5 – ×3,7 dépasse ×25 sur ses objets seuls. S'y ajoutent :

1. **Les offres hors niveau (le plus gros levier).** À 20 min, un joueur reçoit 17 offres de niveau, 1 à 2 offres de
   boss, environ 4,5 offres de Faille (épique ou mieux, une par héros vivant) et environ 2 offres d'Autel (épique). On
   compare le DPS optimisé à 20 min selon les sources prises :

   | Héros | Niveaux + boss | + forge | + Failles et Autels | Tout |
   |---|---|---|---|---|
   | Fantassin | 654 | 816 (×1,25) | 2 362 (×3,61) | 2 635 (×4,03) |
   | Brèche | 621 | 746 (×1,20) | 2 419 (×3,89) | 2 623 (×4,22) |
   | Sévère | 1 045 | 1 355 (×1,30) | 3 996 (×3,83) | 4 685 (×4,48) |
   | Demain-9 | 1 323 | 1 481 (×1,12) | 5 368 (×4,06) | 5 671 (×4,29) |

   Les Failles et les Autels multiplient le DPS par 3,6 à 4,1. La forge pèse peu.

2. **⚠ Les Uniques ne sont pas limités.** D'après le GDD Objets (R9), « un Unique n'apparaît qu'une fois par partie pour un
   joueur ». Le code (`ItemDB.roll_choices`) ajoute un emplacement Unique sans limite à chaque offre. Dans une offre
   « épique ou mieux », une carte a 18 % de chances d'être Unique (1,5 sur 8,5), soit 44 % de chances par offre. Résultat :
   2,6 à 2,9 Uniques par build optimisé à 20 min. Chacun apporte un facteur multiplicatif (×1,3 de dégâts, ×1,6 de
   compétence, ×0,7 de recharge…) qui se multiplie aux autres. ⚠ De plus, tous les joueurs tirent leurs Uniques dans le
   même flux `uniques:1` (`item_database.gd`, lignes 56 et 58) au lieu de `uniques:<slot>` (GDD Objets R4) : en coop,
   l'Unique d'un joueur dépend de ce que les autres ont tiré avant lui.
3. **Valeurs fortes d'une rareté à l'autre, sans rendements décroissants.**

   | Rareté | Cadence | Canalisation | Recharge de compétence | Puissance |
   |---|---|---|---|---|
   | Épique | +0,7 | +1,4 | −0,48 | +0,4 |
   | Légendaire | +1,0 | +2,2 | −0,62 | +0,5 |

   La Puissance est exemptée du budget (`loot_items.json > budget.exempt`). Deux objets de recharge suffisent à toucher le
   plancher de 0,3 : la compétence part alors 3,3 fois plus souvent, et chaque lancer frappe 2,5 à 7 fois plus fort.
4. **Effets empilables sans limite** (`max_stacks` absent) : Finisher explosif, Gant de surcharge, Vampirisme rouillé. Les
   transformations Bourreau, Orage et Colosse ajoutent un exemplaire de plus. Les compteurs `crescent_count_add`,
   `shard_count_add` et `ember_count_add` montent jusqu'à 99. Les augments épiques de Sévère sont sans limite
   d'exemplaires et la forge ajoute 7 croissants.
5. **Plafonds hors d'atteinte** : `damage_mult` et `skill_damage_mult` plafonnent à ×10. Les seuls plafonds réellement
   atteints sont la recharge minimale (×0,3), l'armure (150 points, soit 60 % de réduction) et le critique (75 %).
6. **L'emballement du tempo.** Une vague se termine quand tout est mort (GDD Gestion de partie, R10 de Vagues), et le
   boss arrive après la vague 8 ou 16 si ce moment vient avant 10:00 ou 20:00. Un joueur fort fait donc défiler les vagues,
   et les Failles et Autels qui vont avec, en 10 à 15 s au lieu de 71. Les niveaux suivent les vagues : la puissance
   *par vague* ne change pas, mais tout arrive beaucoup plus tôt sur l'horloge. C'est le « très vite ».
   **Levier tempo, hors périmètre assumé** : ce document ne le corrige pas, parce que le tempo récompense le bon jeu
   (Pilier 4) sans ajouter de puissance par vague. Si Juan David veut garantir des parties de 30 min, le levier existe :
   une durée minimale de vague (`arena_waves.json > wave_min_duration`, nouvelle clé, 25 à 35 s), sans effet sur l'XP.

### A3. Ce que les ennemis opposent

PV d'un ennemi à la vague `w` : `1 + 0,58 (w − 1) + 0,017 d²` (F1b, rééquilibrage v87). Dégâts : `1 + 0,04 (w − 1)` (F8).

| Vague | Faucheur | Tireur | Tank | Pétard | Faucheur Élite | Dégâts ennemis |
|---|---|---|---|---|---|---|
| 1 | 30 | 20 | 70 | 12 | 150 | ×1,00 |
| 5 | 100 | 66 | 232 | 40 | 498 | ×1,16 |
| 10 | 195 | 130 | 454 | 78 | 974 | ×1,36 |
| 15 | 315 | 210 | 735 | 126 | 1 575 | ×1,56 |
| 20 | 461 | 307 | 1 075 | 184 | 2 303 | ×1,76 |

**Croissance entre la vague 1 et 20 min** (vague 16 environ) :

| Côté ennemis | Côté héros (DPS) |
|---|---|
| PV ×11,7 | ×8 à ×14 (moyen du test) |
| Budget ×3,0 | ×25 à ×40 (moyen réel) |
| Dégâts ×1,6 | ×41 à ×75 (optimisé) |

Côté survie, les PV effectifs passent de ×2,7 (moyen du test) à ×9 (optimisé), contre ×1,6 pour les dégâts reçus.

**Temps pour tuer un ennemi**, Fantassin (dégâts physiques), cible unique, sans temps mort. Le Tank a 40 d'armure et
25 % de résistance physique ; un Tank Élite Blindé en a 90.

| Vague | Build | Faucheur | Tank | Faucheur Élite | Tank Élite Blindé |
|---|---|---|---|---|---|
| 10 | Moyen (test) | 0,72 s | 3,2 s | 3,6 s | 21 s |
| 10 | Optimisé | 0,21 s | 0,9 s | 1,0 s | 6,2 s |
| 20 | Moyen (test) | 0,61 s | 2,7 s | 3,0 s | 18 s |
| 20 | Optimisé | 0,13 s | 0,6 s | 0,6 s | 3,8 s |

**Nettoyage d'une vague** : part des 65 s nécessaire pour tout tuer, modèle du test (60 % du temps à frapper, 2,5 cibles
par coup), moyenne des quatre héros.

| N | Moyen (test) | Moyen réel | Optimisé |
|---|---|---|---|
| 1 | 10 – 16 % | 5 – 7 % | 3 – 6 % |
| 2 | 7 – 13 % | 4 – 6 % | 2 – 5 % |
| 4 | 6 – 11 % | 3 – 5 % | 2 – 4 % |

⚠ Le GDD Vagues F1b annonce 49 % à la vague 20. Ce chiffre a été mesuré avant les transformations du 2026-11-15. Avec les
données actuelles, le modèle du test donne 23 à 27 % pour le Fantassin. Une vague se vide au rythme où les ennemis
apparaissent, pas à celui où ils meurent : **augmenter seulement les PV ne suffira pas** contre le build optimisé.

**Coups encaissables à 20 min** : PV effectifs divisés par les dégâts d'un coup, ennemis de la vague 16.

| Héros, build | Faucheur | Faucheur Élite | Pétard (feu) | Tireur (Faille) | Presse du Recycleur |
|---|---|---|---|---|---|
| Fantassin, moyen (test) | 12,2 | 8,1 | 4,2 | 12,7 | 4,1 |
| Brèche, moyen (test) | 29,7 | 19,8 | **6,2** | 18,5 | 9,9 |
| Sévère, moyen (test) | 7,2 | 4,8 | 3,1 | 9,4 | 2,4 |
| Demain-9, moyen (test) | 6,2 | 4,2 | 2,8 | 8,5 | 2,1 |
| Brèche, optimisé | 57,8 | 38,6 | 11,6 | 34,7 | 19,3 |
| Sévère, optimisé | 30,4 | 20,3 | 8,0 | 24,1 | 10,1 |

⚠ `StatFormulas.effective_health` compte l'armure contre tous les dégâts, alors que `CombatMath.resolve_damage` ne
l'applique qu'aux dégâts **physiques**. Le feu (Pétard, Incendiaire, Coulée), la Faille (Tireur, Mère-Crachat,
Astrarique) et la foudre ne sont pas réduits. Brèche, le seul « tank », n'est solide que contre la moitié des menaces.

### A4. Boss : durée des combats

**Solo**, en secondes : `PV ÷ (DPS × 60 %)`, avec le DPS interpolé à l'heure moyenne du combat (10,5 min, 20,5 min et
26 min ; par exemple 7 800 ÷ (0,6 × 211) = 61 s pour le Fantassin moyen). Cibles du GDD Boss F1 : 60 – 90 s à 10:00 et
20:00, 120 – 180 s pour le final.

| Build | 10:00 (7 800 PV) | 20:00 (22 000 PV) | Final (60 000 PV) |
|---|---|---|---|
| Moyen (test) : Fantassin / Brèche / Sévère / Demain-9 | 61 / 60 / 43 / 33 | 68 / 66 / 39 / 33 | 127 / 118 / 68 / 62 |
| Moyen réel | 30 / 31 / 20 / 17 | 22 / 22 / 13 / 12 | 44 / 47 / 24 / 25 |
| Optimisé | 19 / 20 / 13 / 11 | 13 / 13 / 8 / 6 | 27 / 26 / 15 / 11 |

Le test ne valide que le Fantassin moyen, sans Failles ni forge. En partie réelle, les boss durent 3 à 10 fois moins
que la cible.

**Coop**, moyenne des héros, N = 1 / 2 / 3 / 4.

- **PV** : `× (1 + k (N − 1))` ; la règle actuelle est `k = 0,75` (GDD, code).
- **Temps de frappe** : le héros visé frappe 60 % du temps, les autres 80 % (hypothèse ; ils esquivent moins).
- **DPS utilisé** : le DPS moyen des quatre héros. La durée calculée avec ce DPS moyen (colonne N = 1 : 46 / 47 / 85 s)
  est plus courte que la moyenne des quatre durées solo (49 / 52 / 94 s), parce que les héros rapides pèsent davantage.
- **Forge** : les builds « moyen réel » et « optimisé » la comptent. ⚠ Dans le code, la forge est refusée à plusieurs
  (A5) : en coop réelle, il faut retirer 12 à 30 % de DPS à ces deux lignes.

| `k` | Build | 10:00 | 20:00 | Final |
|---|---|---|---|---|
| 0,75 (actuel) | Moyen (test) | 46 / 35 / 32 / 30 | 47 / 35 / 32 / 30 | 85 / 64 / 58 / 55 |
| 0,75 | Moyen réel | 23 / 17 / 16 / 15 | 16 / 12 / 11 / 10 | 32 / 24 / 22 / 21 |
| 0,75 | Optimisé | 15 / 11 / 10 / 10 | 9 / 7 / 6 / 6 | 17 / 13 / 12 / 11 |
| 1,0 | Moyen (test) | 46 / 40 / 38 / 37 | 47 / 40 / 38 / 37 | 85 / 73 / 70 / 68 |
| 1,25 | Moyen (test) | 46 / 45 / 44 / 44 | 47 / 45 / 44 / 44 | 85 / 82 / 81 / 81 |

**Réponse à la question « ×1,75 / ×3,25 suffit-il ? »** Non.

- À 4 joueurs, le DPS total vaut environ 5 fois celui d'un solo (4 joueurs, et 3 d'entre eux frappent plus souvent),
  contre des PV ×3,25. Le combat dure 0,65 fois le solo.
- Il faudrait `k = 1,33` pour retrouver la durée solo, ou `k = 1,0` si les attaques coop ramènent le temps de frappe à
  60 % pour tout le monde.
- Quatre joueurs optimisés tuent le boss de 20:00 en **6 s**. Aucun `k` raisonnable ne rattrape ça : il faut d'abord
  freiner la puissance (A2), puis régler `k`.
- **Déséquilibre** : le seuil vaut `× (1 + 0,5 (N − 1))`, mais le gain grandit avec N. À 4 joueurs, le boss est étourdi
  1,6 fois plus souvent qu'en solo, avec +25 % de dégâts subis à chaque fois.

### A5. Coop : densité, économie, performances

**Plafond d'ennemis vivants** `max_alive(t)` (GDD F5, code ; plafond 60 selon ADR-0012) :

| N | 0 min | 5 min | 10 min | 15 min | 20 min | Plafond de 60 atteint à | Horde (×1,5) |
|---|---|---|---|---|---|---|---|
| 1 | 6 | 12 | 18 | 24 | 30 | jamais | 45 |
| 2 | 10 | 19 | 29 | 38 | 48 | jamais | 60 |
| 3 | 13 | 26 | 40 | 53 | 60 | 17,5 min | 60 |
| 4 | 17 | 34 | 50 | 60 | 60 | **12,7 min** | 60 |

Le moment où le plafond est atteint tient compte de l'arrondi du code (`roundi` : 59,5 suffit). La difficulté multiplie
aussi le plafond (`difficulty_rules.gd`, `alive_mult`) : à N = 4, il est atteint dès **8,1 min en Difficile** et
**4,8 min en Cauchemar**.

**Densité par joueur.** Oui, à N = 4, `M(N) = 2,8` dépasse le plafond (30 × 2,8 = 84 > 60) dès 12,7 min.

- **Ennemis à l'écran** : en fin de partie, 30 par joueur en solo, 15 par joueur à 4.
- **PV totaux à abattre par joueur**, relatifs au solo : `M(N) / N` = 0,8 à 2 joueurs, 0,73 à 3, 0,7 à 4.

La coop actuelle est donc **plus facile** que le solo, avant même de compter l'entraide et le temps de frappe plus long
des joueurs non visés.

**⚠ Or et ferrite multipliés par `M(N)`.** Le GDD Monnaies dit « butin individuel ». Le code
(`LootPickup.drop_for_kill`) tire un lot **complet** par joueur pour chaque ennemi tué, sans diviser, alors que l'XP est
divisée par `M(N)`.

| Ressource | Solo | N = 4 |
|---|---|---|
| Or à 10,7 min | 371 | 863 |
| Or à 21,4 min | 930 | 2 281 |
| Ferrite à 13 min | 14 | 33 |
| Ferrite à 19 min | 23 | 59 |
| Rang de forge à 15 min | 4 | ⚠ **aucun** dans le code (voir ci-dessous) ; 7 avec une forge par joueur sans division ; 4 avec la division P7 |

**⚠ La forge est réservée au solo.** `MatchServer.can_use_forge()` exige un seul héros, et `forge_hero()` renvoie
`null` à plusieurs (`match_server.gd`, lignes 457 à 459 et 500 à 503). En coop, l'or ne sert donc qu'au Marchand, qui
devient gratuit en pratique, et chaque héros perd le gain de la forge (×1,12 à ×1,30 sur le DPS optimisé à 20 min).
**Décision proposée : une forge par emplacement** (portefeuille et rangs par joueur, ouverte entre les vagues à chaque
joueur vivant), avec l'or divisé par P7. Chaque joueur retrouve alors le rang du solo (4 à 15 min).

**Performances** (ADR-0012 : 16,6 ms par image, 60 ennemis, 2 000 appels de dessin). Mesures sur la VM, sans GPU
(`production/qa/monstres-3d-2026-11-14.md`, `arene-2026-11-14.md`) :

- **Processeur** : simulation à 60 ennemis en 3,0 à 3,4 ms en moyenne, 4,5 à 4,7 ms au 95e centile, pour un budget
  simulation + physique de 6 ms.
- **Appels de dessin** : 442 à 526.

Quatre héros ajoutent leurs requêtes de coups (ADR-0004 : 0,5 ms), leurs projectiles (croissants, éclats, flammèches) et
leurs effets. Le rendu reste loin des 2 000 appels de dessin. Le processeur et le réseau sont la vraie limite :
60 ennemis × environ 20 octets × 20 Hz ≈ 24 ko/s, plus les héros, projectiles et gemmes, pour une cible de 40 ko/s en
descente (ADR-0015). **Butin au sol** : `LootPickup.drop_for_kill` crée un lot par joueur et par ennemi. À 4 joueurs, il
y a donc 4 fois plus d'objets au sol (plafond `pickup.max_on_ground` = 60, puis regroupement) et 4 fois plus
d'événements d'apparition et de ramassage à diffuser. À mesurer dans CA-15.

### A6. Après le lot d'équilibrage du 2026-11-22 (code)

Décisions de Juan David : Q1 A (freins solo et coop), Q2 A (vagues), Q3 A (boss). **Modèle de référence désormais dans le
jeu** : `tests/balance/balance_model.gd` (recommandation 1). Il joue la partie avec le vrai code : offres de
`ItemDB.roll_choices` (Uniques limités, affinités, carte de kit), `StatBlock` (rendements décroissants, hâte), Failles
(`RiftRules`), Autels (`EventRules`), forge (`RunForge`, revenus de `DropTables` sur des vagues de `WaveComposer`), transformations.
Il remplace les scripts Python pour les chiffres ci-dessous (40 graines ; mêmes trois builds qu'en tête de section ;
« avant » = données v26 mesurées par ce modèle, d'où de petits écarts avec A1).

**Valeurs changées (données v27)** : rendements décroissants K = 3 / 1,5 / 3 et hâte sur les trois recharges ; 1 Unique par
partie ; Faille « rare ou mieux » ; `max_stacks` 2 (Finisher explosif, Gant de surcharge, Vampirisme rouillé),
croissants / tessons / flammèches en plus ≤ 6 / 10 / 4 (voie de forge « croissant » 7 → 6) ; parité (affinités du
Fantassin puissance et cadence 1,4 ; Brèche 1,4 / 1,3 / vitalité 1,3 / armure 1,6 ; Demain-9 0,8 / 1,0 / 1,2 / 0,8 ;
arrachement de rouille 8 → 12 ; flammèches de Sévère 9 → 7, aucun changement au niveau 1) ; PV des boss 7 800 → 11 500,
22 000 → 30 500, Grand Recycleur 60 000 → 94 000 ; coop : `k` = `s` = 1,35 (données v28, voir « Boss en coop » ci-dessous ;
1,0 en v27), `h` = 0,2, `p₂` = 0,25, or divisé.

**DPS à 20 min** (cible unique) :

| Héros | Moyen (test) avant → après | Moyen réel avant → après | Optimisé avant → après | Uniques (optimisé) |
|---|---|---|---|---|
| Fantassin | 502 → 354 | 1 147 → 632 | 2 082 → 852 | 2,05 → 0,82 |
| Brèche | 517 → 452 | 1 068 → 669 | 2 042 → 1 108 | 1,68 → 0,88 |
| Sévère | 768 → 431 | 1 938 → 747 | 3 282 → 1 120 | 1,90 → 0,90 |
| Demain-9 | 948 → 513 | 2 132 → 713 | 3 688 → 1 122 | 1,82 → 0,75 |

- Le moyen réel est divisé par 1,8 à 3,0, l'optimisé par 2,4 à 3,3. L'écart optimisé / moyen réel passe de 1,7 – 1,9 à
  1,35 – 1,66.
- **Parité (CA-16)** : ×0,92 / 0,97 / 1,08 / 1,03 la moyenne (×0,73 / 0,68 / 1,23 / 1,36 avant).
- **Chance** : le 10 % le plus chanceux du moyen réel fait 1,4 à 1,7 fois la moyenne (1,4 à 1,6 avant) : les freins
  baissent la puissance de toutes les parties, pas l'écart relatif dû à la chance.

**Boss solo, build moyen réel** (s ; cible 60 – 90, final 120 – 180), Fantassin / Brèche / Sévère / Demain-9 :

| Combat | Avant (v26) | Après (v27) |
|---|---|---|
| 10:00 | 43 / 42 / 28 / 25 | 79 / 69 / 66 / 70 |
| 20:00 | 31 / 34 / 18 / 17 | 80 / 75 / 67 / 70 |
| Final | 50 / 51 / 26 / 23 | 167 / 156 / 128 / 135 |

⚠ Un joueur qui ne prend ni Failles ni forge (build « moyen du test ») met environ 1,3 fois plus longtemps à 10:00 et
1,4 à 1,8 fois plus longtemps ensuite (final du Fantassin vers 5 min). La cible est le build moyen réel (décision du
2026-11-22).

**Boss en coop** (moyenne des héros, temps de frappe F7 : visé 60 %, autres 80 %), durée et rapport au solo :

| Combat | N = 1 | N = 2 | N = 3 | N = 4 |
|---|---|---|---|---|
| 10:00 | 71 s | 71 s (×1,01) | 71 s (×1,01) | 72 s (×1,01) |
| 20:00 | 73 s | 73 s (×1,01) | 73 s (×1,01) | 73 s (×1,01) |
| Final | 145 s | 146 s (×1,01) | 146 s (×1,01) | 146 s (×1,01) |

Données v28, `k` = `s` = 1,35. Avant : v26 (`k` = 0,75) 10:00 à 33 / 25 / 21 s pour N = 1 / 2 / 4 ; v27 (`k` = 1,0)
×0,86 / ×0,82 / ×0,80 à N = 2 / 3 / 4. **Pourquoi 1,35** : le ciblage du code (lecture seule de `src/gameplay/bosses/`)
vise un seul héros (menace du GDD IA F1, `enemy_base.gd:271`, `_find_target`) ; les zones touchent tous les héros
présents, mais aucune attaque n'est lancée sur chaque héros. Les héros non visés frappent donc plus (80 % contre 60 %,
F7) et N héros font `1 + 4/3 (N − 1)` fois les dégâts du solo. `k` = `s` = 1,35 garde la durée et la fréquence
d'étourdissement du solo (×1,01 et ×1,01 à 1,01), tests `boss_ttk_test.gd` (`test_coop_boss_durations_stay_close_to_solo`,
`test_coop_stagger_frequency_matches_solo`). **Ciblage à la menace (données v35, décision de Juan David du 2026-11-22,
B4)** : le boss vise désormais en priorité le héros qui lui inflige le plus de dégâts. Remesuré dans le pire cas (le plus
gros DPS de l'équipe toujours visé, toutes les équipes de 2 à 4 héros) : ×1,01 à ×1,03 le solo
(`test_coop_boss_durations_stay_close_to_solo_when_the_top_damage_dealer_is_targeted`) : `k` = `s` = 1,35 conservés.

**Révision du 2026-12-04 (données v116, `k` = `s` = 1,0)** : au test coop à 3 du 2026-12-03 (Sévère, Fantassin,
Demain-9), la barre du boss bougeait à peine. Avec 1,35, la coop ne tenait la durée solo que si les non-visés frappent
80 % du temps (hypothèse F7, jamais mesurée) ; à 60 %, elle durait jusqu'à ×1,26 le solo. Avec 1,0 : ×0,86 / ×0,82 /
×0,80 à N = 2 / 3 / 4 (×0,81 à ×0,89 quand le plus gros DPS est visé), et ×1,0 au pire. Nombre d'étourdissements par
combat inchangé (`s` = `k`). La bande CA-07 passe de [0,9 ; 1,1] à [0,78 ; 1,05] : la coop dure au plus autant que le
solo. Choix délégué par Juan David (« je te laisse choisir le mieux »), à confirmer en partie à plusieurs.

**Vagues en coop** : charge par joueur `L(N)` = 0,96 / 1,03 / 1,12 (0,80 / 0,73 / 0,70 avant) ; nombre d'ennemis et
plafond de 60 inchangés (ADR-0012, `M(N)` non modifié). **Économie** : or par joueur = 1,00 fois la part du solo à N = 2, 3
et 4 sur 1 000 graines (1,6 / 2,2 / 2,8 avant), ferrite 2,63 / 1,88 / 1,46 pour 100 Faucheurs (cible 2,62 / 1,91 / 1,50).
**Nettoyage des vagues** (Fantassin moyen du test) : 25 % à la vague 10, 52 % à la vague 20 (cible 15 – 60 %).

## Detailed Design

### Règles communes de la coop

1. **Joueurs** : 2 à 4, un héros chacun. Deux joueurs peuvent prendre le même héros en PVE (GDD Héros : les marques de
   rouille restent par héros). (GDD)
2. **Aucune pause, aucun ralenti propre à un joueur.** Les offres d'objets sont mises en attente et s'ouvrent quand le
   joueur le décide, et automatiquement pendant sa mort. Le menu s'affiche par-dessus le jeu sans l'arrêter. Les
   micro-pauses d'impact sont visuelles et locales. (GDD, code : `MatchServer.set_paused` refuse la pause en multi)
3. **`N` = héros connectés**, morts et en réapparition compris. Un joueur déconnecté depuis plus de 60 s n'est plus compté
   à partir de la vague suivante. (proposition ; aujourd'hui le code compte `server.heroes().size()`)
4. **Le serveur fait autorité** sur les dégâts, les apparitions, l'XP, le butin et les offres. (GDD, ADR-0006)
5. **Pas de tir ami** : les zones d'effet ignorent les alliés. (GDD Combat R9)
6. **Une forge par joueur** : chaque emplacement a sa forge (rangs, mutations) et son portefeuille, utilisables entre
   les vagues par chaque joueur vivant. (code depuis le plan E06b, 2026-11-21 : `MatchServer.can_use_forge(slot)`,
   `buy_at_forge(action, slot)` ; l'écran du Forgeron sert le joueur local, sans pause)
7. **Difficulté et coop se multiplient** : `PV = PV_type × mult_vague × enemy_health_mult × H(N)`, dégâts
   `× enemy_damage_mult` (sans terme N), budget `× budget_mult × M(N)`, plafond `min(round(base × alive_mult × M(N)) ; 60)`.
   Les boss ne changent pas avec la difficulté (GDD). (proposition pour H(N) ; le reste est le code)
8. **Pause entre les vagues à plusieurs** (premier test entre amis, 2026-11-22 : « laisser plus de temps entre les
   manches pour les augments et la forge, le délai est serré » ; code, données v41). Rien ne se met en pause à
   plusieurs, alors que le solo se fige pendant la forge et l'offre : 6 s ne suffisaient pas. La pause dure au moins
   `coop_break.base` (12 s). Ensuite, tant qu'un joueur **vivant et présent** a sa forge, l'étal du Marchand ou son offre ouvert, elle
   l'attend, jusqu'à `coop_break.hold_max` (45 s) depuis son début. Un héros à terre, parti ou coupé ne retient personne.
   Le HUD montre « Vague suivante dans 8 s », puis « on attend J2, J3 (forge, marchand ou offre) » (invité : les valeurs de
   l'hôte, protocole 4). Le temps passé au-delà de la pause du solo sort de l'**horloge de rythme** (F14) : boss à
   l'heure, enrage, limite de temps, ennemis vivants, valeur de l'XP et délai de réapparition gardent le rythme du solo.
9. **Rejouer ensemble** (même test). Après une victoire ou une défaite en ligne, la connexion reste ouverte. « Rejouer
   ensemble » ramène chaque joueur au salon, à l'accueil, avec les mêmes joueurs et le héros qu'il jouait. Chacun
   peut changer de héros, se remet prêt, et l'hôte relance (même mode et même difficulté, modifiables). « Quitter vers
   le hub » quitte le salon ; si c'est l'hôte, le salon se ferme pour tous. Un abandon de l'hôte ferme la session
   comme avant. Un invité coupé à la fin de la partie (délai de grâce) perd sa place ; un nouveau venu peut entrer au
   salon rouvert.

### Mise à l'échelle des vagues selon N

| # | Règle | Statut |
|---|---|---|
| V1 | Budget, nombre moyen d'Élites et plafond d'ennemis vivants × `M(N) = 1 + 0,6 (N − 1)` (×1,6 / ×2,2 / ×2,8) | GDD F7, code |
| V2 | Plafond global de 60 ennemis vivants quel que soit N | GDD R15, ADR-0012, code |
| V3 | PV ennemis inchangés par N | GDD F7 — **remplacé par V4** le 2026-11-22 |
| V4 | **PV des ennemis × `H(N) = 1 + 0,2 (N − 1)`** (×1,2 / ×1,4 / ×1,6), Élites comprises, boss exclus | code (2026-11-22, décision Q2 A) : `WaveComposer.health_multiplier(w, cfg, N)`, `arena_waves.json > coop_health_per_player` |
| V5 | **Second affixe d'Élite** à partir de N = 3, avec une probabilité `0,25 × (N − 2)` (25 % à 3, 50 % à 4). Les deux affixes sont tirés sans remise dans `spawns` | code (2026-11-22) : `WaveComposer.insert_elites(…, heroes)`, `affix2` des Élites (`enemy_base.gd`, effets cumulés, libellé « RAPIDE · BLINDÉ »), `coop_second_affix_per_player` ; sous 3 héros, aucun tirage de plus |
| V6 | **Ennemis qui contrent un build**, à partir de la vague 10 en coop et de la vague 14 en solo. Ce sont de nouveaux affixes d'Élite tirés comme les autres (tableau ci-dessous). Jamais deux contres sur le même Élite | proposition |
| V7 | La vague se compose avec le N du début de vague. Un départ ou une arrivée change seulement la vague suivante | code pour H(N) (`wave_manager._wave_heroes`, 2026-11-22) ; proposition pour le reste |

**Pourquoi les PV plutôt que le nombre** (comparaison demandée). Pour chaque approche :

| Approche | Difficulté | Lisibilité à 4 | Performances | Verdict |
|---|---|---|---|---|
| (a) **Plus d'ennemis** (`M(N)` plus grand) | Monte, mais bloquée par le plafond de 60 dès 12,7 min à 4 (8,1 min en Difficile) ; nourrit aussi les effets « à la mort » (vol de vie, Sablier) | Baisse : plus de cercles et de silhouettes qui se chevauchent | Coûte : IA, physique et instantanés réseau (~0,4 ko/s par ennemi) | Garder `M(N)` tel quel, ne pas l'augmenter |
| (b) **Ennemis plus forts** (PV ×`H(N)`) | Rattrape la charge par joueur (`M × H / N` = 0,96 / 1,03 / 1,12) | Neutre | Gratuit | **Retenu (V4)**, avec un `k` modéré (au-delà, les ennemis deviennent des éponges) |
| (b') Dégâts ennemis × N | Punit surtout le joueur visé, pas le groupe | Neutre | Gratuit | Écarté : les coups reçus ne dépendent pas de N |
| (c) **Autres types** : Élites plus fréquentes, affixes, contres | Monte la menace par cible, pas le nombre | Bonne si chaque contre a une forme et une couleur propres | Faible (un Élite = un ennemi) | **Retenu (V5, V6)**, en dosant |

**Contres de build** (V6, proposition) : chaque contre a un contre-jeu évident et un signe visible depuis la caméra.

| Affixe | Effet | Build contré | Contre-jeu | Signe visible (couleur permise) |
|---|---|---|---|---|
| **Bouclier frontal** | −80 % de dégâts reçus de face (cône de 60°), comme le bouclier du Tank | Mêlée frontale, Sévère en ligne | Le contourner, Bond du bélier, Demain-9 dans son dos | Plaque de fer brut, grise et carrée, devant lui : forme et matière seulement, aucune couleur réservée (ce n'est pas une attaque) |
| **Dispersé** | −50 % de dégâts reçus des zones (`tag` de zone, sceau, onde, Citadelle) | Builds de zone (Sévère, Brèche) | Coups directs, lame boomerang | Silhouette en éclats, anneau pointillé |
| **Corrosif** | Ses coups appliquent −50 % de soins reçus pendant 4 s | Vol de vie (Demain-9, Colosse, Vampirisme) | L'éviter, le tuer en premier | Armes rongées brun rouille avec des bulles, et icône « goutte barrée » sur la barre de vie du héros touché ; aucune couleur réservée (le vert acide reste aux tirs) |
| **Ancré** | Insensible au recul et à l'aspiration | Contrôle (Brèche, Sévère) | Dégâts bruts | Chaînes au sol, sans couleur |
| **Miroir** | Renvoie 1 projectile sur 3 vers le lanceur, au plus un renvoi par 0,5 s. Dégâts renvoyés = dégâts de base de l'Élite × `wave_damage_scale` (dégâts d'un coup de cet ennemi à cette vague, jamais ceux du lanceur), plafonnés à 10 % des PV max du lanceur | Croissants, éclats, flammèches | Mêlée | Reflet argenté, sans couleur réservée |

Le *Blindé* existant (+50 d'armure) contre déjà les builds physiques.

### Améliorations (augments) en multijoueur

> **Statut** : proposition UX (2026-11-21), à valider par Juan David. Rien n'est encore décidé. Cette section part de
> l'existant : GDD Écran d'amélioration R1, R4 à R7, Objets & raretés R6 et ses cas limites, XP & niveaux, HUD R1 et
> Game Concept Open Question 1.
> **Contraintes posées par Juan David** : en multijoueur, **pas de pause**, et **aucun joueur n'a de ralenti que les
> autres n'ont pas**.

**Réponse courte** : non, le jeu ne s'arrête pour personne. Monter de niveau **met une offre en réserve**. Le joueur
l'ouvre quand il veut avec une touche dédiée. Elle s'ouvre seule quand il meurt. L'écran devient alors une **bande de
cartes compacte en bas de l'écran** : le héros garde le déplacement, la caméra (à la souris), l'attaque et le dash.

#### Existant et écarts

**Ce que prévoient déjà les GDD**
- Solo : l'offre s'ouvre tout de suite et met le jeu en pause (Écran R1, Objets R6, Game Concept OQ1 : « en solo, la
  pause actuelle est conservée »).
- Multijoueur : l'offre passe **en attente**. Le joueur l'ouvre avec l'action `open_offer` (Tab par défaut), ou elle
  s'ouvre seule à sa mort. Échap la remet en attente avec les mêmes cartes. Il n'y a pas de refus possible. Le HUD
  affiche « Offre ×N [Tab/clic] » en bas à gauche.
- Pendant le choix, il n'y a **pas d'invulnérabilité** (anti-abus en PVP). Le GDD prévoit une surimpression non
  bloquante, un choix aux touches 1/2/3 sans arrêter de bouger, et une ouverture repoussée pendant un hit-stop
  (Objets, Edge Cases).
- L'offre est **tirée au moment de la montée de niveau** (Objets R6), pour qu'une même graine donne les mêmes offres.
- Le délai de réapparition est gelé tant qu'une offre est ouverte (Gestion de partie F2 et R8).

**Ce que fait réellement le code** (lu dans `src/ui/levelup_ui.gd`, `levelup_model.gd`, `src/core/settings_model.gd`,
`src/gameplay/player/local_input.gd`, `src/gameplay/match/match_server.gd`, `src/gameplay/items/offer_ledger.gd`,
`src/ui/combat_hud_model.gd`, `src/ui/hud_sheet.gd`)

| # | Écart | Où | Conséquence pour le joueur |
|---|---|---|---|
| E1 | **L'offre est tirée à l'ouverture**, pas à la montée de niveau. `_open_next()` appelle `MatchServer.open_offer()` seulement quand l'écran s'ouvre. (Constat partagé par un autre agent.) | `levelup_ui.gd` `_open_next`, `match_server.gd` `open_offer` | En multijoueur, les cartes dépendent du moment où l'on ouvre : inventaire, `luck` et augments exclus changent entre-temps. Cela contredit Objets R6 et la règle 6 de Hasard à graine (même graine + mêmes choix ⇒ mêmes offres). |
| E2 | **Un seul joueur est servi** : `const SLOT := 1`. La file d'offres vit **dans l'interface du client** (`LevelupModel._queue`), pas sur le serveur. | `levelup_ui.gd` l. 17, `levelup_model.gd` | Le serveur ne sait pas combien d'offres un joueur a en attente. Une déconnexion ou une reconnexion perd la file. Le registre serveur `offer_ledger.open_offers(slot)` existe déjà mais personne ne s'en sert pour la file. |
| E3 | **L'action `open_offer` n'existe pas.** Le code se rabat sur `sheet` (Tab au clavier, View/Back à la manette). L'ADR-0010 cite aussi une action `pause` qui n'existe pas. | `settings_model.gd` ACTIONS, `levelup_ui.gd` `open_action()` | Tab ouvre l'offre **et** affiche le tableau de bord en même temps : `hud_sheet.gd` lit `Input.is_action_pressed("sheet")` à chaque image, et `set_input_as_handled()` ne l'en empêche pas. |
| E4 | **Les commandes de l'écran entrent en conflit avec le combat**. Espace (saut) et A (saut) sont aussi `ui_accept`, donc **sauter prend la carte sélectionnée**. Y est l'Ultime **et** la relance, donc **lancer l'Ultime brûle une relance**. Dans Godot 4, `ui_left` / `ui_right` suivent par défaut le stick gauche (à confirmer dans Projet > Paramètres > Carte d'entrées) : **se déplacer change de carte**. | `levelup_ui.gd` `_input` | En multijoueur, le héros est censé rester jouable. Ces doublons provoquent des choix et des relances par accident. |
| E5 | **Pendant le verrou anti-clic (0,5 à 1,5 s), tout appui est absorbé**, y compris le dash, l'Ultime et le saut. Le verrou passe par `_input` et `set_input_as_handled()`, alors que `LocalInput` lit ces actions dans `_unhandled_input`. | `levelup_ui.gd` l. 186-191 | En multijoueur, ouvrir l'offre **retire le dash pendant 0,5 à 1,5 s**. C'est justement le moment le plus dangereux. |
| E6 | **La souris est libérée** (`MOUSE_MODE_VISIBLE`), ce qui coupe la caméra souris **et** la caméra au stick droit (`gamepad_look` exige une souris capturée). Un voile noir à 72 % couvre l'écran, et ce voile absorbe probablement les clics, donc l'attaque. | `levelup_ui.gd` `_build_ui`, `_open_next` ; `local_input.gd` | Le GDD dit que le héros reste contrôlable. En réalité, il marche à l'aveugle, sans caméra ni attaque à la souris. |
| E7 | Après un choix en multijoueur, s'il reste des offres, **l'écran se ferme** : `should_auto_open` est faux tant qu'on est vivant. | `levelup_ui.gd` `_pick` | Il faut rappuyer sur la touche pour chaque offre. |
| E8 | **Le gel de la réapparition n'est pas par joueur** : il repose sur un seul booléen `MatchServer.offer_open`, et `MatchMath.advance_respawn` gèle le délai unique. | `match_server.gd` l. 70 et 285 | Correct en solo. En multijoueur, l'offre d'un joueur gèlerait le délai d'un autre. Il faut décider si l'on gèle quand même (voir règle 9). |
| E9 | Le texte du HUD **écrit « Tab » en dur** (`pending_offers_text(count, key = "Tab")`). Il ne suit ni le remappage ni la manette. « [clic] » ne peut pas marcher, puisque la souris est capturée en jeu. | `combat_hud_model.gd` l. 116 | L'indicateur ment dès qu'on remappe la touche ou qu'on joue à la manette. |
| E10 | Je n'ai pas trouvé de report de l'ouverture pendant un hit-stop (**non vérifié**). Les textes de l'écran sont écrits en dur (`HINT_TEXT`, titres), alors que les règles UI imposent la traduction. | `levelup_ui.gd`, `levelup_model.gd` | Non bloquant, à reprendre au passage. |

Ce qui **marche déjà et qu'on garde** : la file et le titre « (1/2) », la remise en attente avec les **mêmes cartes**
(`shelve_current` garde l'id et les objets), l'ouverture automatique à la mort (`hero_died`), la fermeture sans choix
en fin de partie, le refus du double envoi (serveur et modèle), la relance dans `loot_reroll:<slot>`, le verrou
anti-clic (réglages dans `progression.json`) et `MatchServer.set_paused` qui refuse la pause en multijoueur.

#### Options comparées

| Option | Ressenti | Équité entre joueurs | Risque de mourir pendant le choix | Complexité | Lisibilité | Manette |
|---|---|---|---|---|---|---|
| **1. Réserve + touche dédiée, sans pause** (base des GDD) | Fluide : « je choisis quand je respire ». Petit stress si l'on ouvre au mauvais moment. | Bonne : mêmes règles pour tous, personne n'est ralenti. | Faible à moyen. Le joueur choisit le moment, et la mort ouvre l'offre dans un moment sûr. | Moyenne : file côté serveur, nouvelle action, indicateur. | Bonne si l'indicateur est clair. Risque d'oublier ses offres. | Bonne avec un bouton libre (LB) et une navigation qui ne prend pas le stick gauche. |
| **2. Choix minuté (8-10 s, choix auto à la fin)** | Stressant. Le débutant subit un choix au hasard, contraire au pilier 2 (« le hasard au service du joueur »). | Correcte, mais pénalise ceux qui lisent lentement (accessibilité). | Élevé : le chrono force à regarder les cartes en plein combat. | Faible à moyenne. | Moyenne : le chrono ajoute du bruit. | Correcte. |
| **3. Pause collective (tout le monde a une offre, ou vote)** | Coupures fréquentes : 4 joueurs × 20 à 25 niveaux, rarement en même temps. Le vote crée de l'attente et des disputes. | Mauvaise : le plus lent bloque les autres, et le vote se prête au sabotage (anti-pilier : « pas de sabotage de sa propre équipe »). | Nul pendant la pause. | Élevée (réseau, vote, reprise). | Bonne. | Bonne. |
| **4. Protection pendant le choix (réduction de dégâts, bulle, invulnérabilité brève)** | Rassurant. | **Mauvaise** : on garde des offres en réserve comme bouclier d'urgence (« j'ouvre une offre pour encaisser le boss »). En PVP, c'est un abus direct. Les GDD l'interdisent déjà. | Faible, mais c'est le problème. | Moyenne. | Moyenne : une bulle de plus brouille le combat. | Bonne. |
| **5a. Surimpression compacte, choix sans menu (molette/stick droit + touche, ou 1/2/3)** | Très fluide : on ne quitte jamais le combat des yeux. | Bonne. | Le plus faible des options sans pause. | Moyenne : demande de revoir la mise en page et les entrées. | Bonne si la carte sélectionnée montre son texte complet. | Bonne (voir « Touche proposée »). |
| **5b. Ouverture automatique entre les vagues ou en zone sûre** | Pratique, mais peut interrompre la marche vers la forge ou le marchand. | Bonne. | Faible. | Faible : la phase `BREAK` existe. | Bonne. | — |
| **5c. Cartes tirées à l'ouverture** (comportement actuel du code) | Invisible pour le joueur. | Douteuse : on peut attendre avant d'ouvrir pour améliorer son tirage. | — | Faible (déjà là). | — | — |
| **5d. Cartes tirées à la montée de niveau** (GDD) | Invisible. | Bonne : le moment d'ouverture ne change rien, et c'est reproductible avec la graine. | — | Moyenne : stocker l'offre et gérer le cas « `max_stacks` atteint entre le tirage et l'ouverture », déjà prévu. | — | — |
| **5e. Réserve plafonnée (ex. 5 offres max)** | Le plafond oblige à faire quelque chose quand il est atteint : choix auto (mauvais, voir option 2) ou perte de l'offre (punitif). | Neutre. | — | Faible. | Bonne. | — |

**Recommandation** : options **1 + 5a + 5d**, avec un **rappel** entre les vagues plutôt qu'une ouverture forcée (5b
en version douce). **Pas de plafond strict**, mais un rappel qui s'intensifie. On écarte 2, 3 et 4 : elles violent la
contrainte « pas de ralenti propre à un joueur » (3 et 4), le pilier 2 (2) ou l'anti-pilier sabotage (3).

#### Règles recommandées

1. **Réserve.** En multijoueur, chaque montée de niveau, et chaque récompense de boss, ajoute une **offre en réserve**
   pour ce joueur. Le jeu ne s'arrête jamais, ni pour lui ni pour les autres. Aucun effet de protection, de ralenti ou
   de soin n'est lié à l'écran.
2. **Tirage à la montée de niveau** (Objets R6, corrige E1). Le serveur tire les cartes dans `loot:<slot>` **au tick
   de la montée de niveau** et les enregistre dans `offer_ledger`. La file d'attente d'un joueur est la liste
   `offer_ledger.open_offers(slot)`, tenue **côté serveur** (corrige E2). Le client affiche seulement cette file. Les
   textes « Nouveau / ×2 → ×3 » et « avant → après » se calculent **à l'ouverture**, sur l'état réel du héros.
3. **Ordre.** Les offres de boss passent devant, comme aujourd'hui. Ensuite, les offres sortent dans l'ordre des
   niveaux. Le titre indique « NIVEAU 7 (1/3) ».
4. **Ouverture.** Le joueur ouvre la réserve avec l'action **`open_offer`** (C / LB, voir « Touche proposée »). Si la
   réserve est vide, la touche ne fait rien, sauf un petit son « vide ». L'offre s'ouvre **automatiquement** dans un seul
   cas : la **mort** du héros (existe déjà), y compris pendant un combat de boss. La réapparition n'ouvre rien ; une
   offre déjà ouverte à ce moment reste ouverte. Cette règle est la seule : B9 et les cas limites ci-dessous s'y
   alignent.
5. **Surimpression compacte, pas d'écran plein.** En multijoueur, pas de voile noir. Trois cartes réduites
   s'affichent dans le **tiers bas**, au-dessus de la barre de vie, et la carte sélectionnée est agrandie avec son texte
   complet. Le centre de l'écran reste libre (HUD R2). **La souris reste capturée** : caméra souris, attaque, compétence,
   Ultime, saut et dash continuent de marcher (corrige E6).
6. **Commandes de l'écran séparées du combat** (corrige E4) : aucune commande de l'écran n'utilise `ui_accept`,
   `ui_left` ou `ui_right` en multijoueur. Détail dans « Touche proposée ».
7. **Verrou anti-clic conservé, mais sans voler d'entrées** (corrige E5). Pendant le verrou (0,5 / 0,35 / 1,5 s), seules
   les commandes **de l'écran** (prendre, relancer) sont ignorées. Les actions de combat passent toujours. Le verrou
   compte le silence sur les seules commandes de l'écran. Continuer à attaquer ne bloque donc plus le choix, puisque le
   clic d'attaque ne sert plus à choisir.
8. **Enchaînement.** Après un choix, s'il reste des offres, la suivante s'affiche **aussitôt** dans la même
   surimpression, avec son propre verrou (corrige E7). Échap / B remet **toute** la réserve restante en attente.
9. **Mort.** À la mort, la réserve s'ouvre seule (existe). En multijoueur, **le délai de réapparition n'est pas gelé** :
   il dure 7,5 à 20 s en coop (Gestion F3), ce qui suffit pour choisir. ⚠ Ce délai coop n'existe que dans le GDD : le
   code applique aujourd'hui à plusieurs les 2 vies partagées et le délai de 3 s du solo (voir « Mort, réanimation et
   défaite »). Cette règle contredit aussi Gestion F2 et R8 (« délai gelé tant qu'une offre est ouverte ») : à mettre à
   jour dans ce GDD-là pour le multijoueur. Geler par joueur n'apporte rien et un joueur
   distrait retarderait le retour de l'équipe. Si l'offre est encore ouverte à la réapparition, elle **reste ouverte**
   en surimpression. L'invulnérabilité de réapparition (2 s) n'est pas prolongée. En solo, le gel actuel ne change pas.
10. **Rappel au bon moment** (option 5b douce). Au début de chaque pause entre deux vagues (`Phase.BREAK`), si la
    réserve n'est pas vide, l'indicateur du HUD pulse une fois et une bannière de 2 s annonce « Offres en attente :
    3 — [C] ». Rien ne s'ouvre tout seul (règle 4).
11. **Pas de plafond strict.** À **3 offres ou plus**, l'indicateur passe en mode insistant : cadre plus grand et
    petite pulsation toutes les 10 s. Accumuler n'apporte aucun avantage, puisque les cartes sont déjà tirées.
12. **Relances.** La relance se fait par un **maintien de 0,5 s** (R au clavier, croix haut à la manette), avec une
    jauge sur le bouton. Un appui bref ne fait rien : la croix ←/→ sert aussi à changer de carte, et R est voisine de E
    (Ultime). Elle ne touche que l'offre affichée, dans `loot_reroll:<slot>` (existe), et reste limitée à 3 par partie.
13. **Autres menus.** Interagir avec la forge (une par joueur, règle commune 6), le marchand ou le menu Échap remet
    l'offre en attente, puis ouvre le panneau demandé. ⚠ Code : `can_use_forge` refuse la forge tant qu'une offre est
    ouverte, et à plusieurs dans tous les cas ; les deux conditions sont à changer. Maintenir Tab (tableau de
    bord) **masque** la surimpression le temps de l'appui, sans l'annuler. Un seul panneau est visible à la fois
    (corrige E3).
14. **Alliés.** Sur le portrait d'un allié (HUD, haut droite), un petit losange doré montre « ◆2 » quand il a des offres
    en attente. Cela aide l'équipe à se couvrir (« je choisis, couvre-moi »). C'est purement informatif.
15. **Indicateur fidèle.** Le texte « Offre ×N [touche] » affiche la **touche réellement liée** à `open_offer` : la
    touche clavier ou le pictogramme manette selon le dernier périphérique utilisé (corrige E9).

#### Touche proposée

**Touches actuelles** (source : `src/core/settings_model.gd` ACTIONS. `project.godot` n'a pas de section `[input]` :
c'est l'autoload `Settings` qui remplit l'`InputMap`. Les `ui_*` gardent les valeurs par défaut de Godot.)

| Action | Clavier / souris | Manette (Xbox) | Remarque |
|---|---|---|---|
| Avancer / reculer / gauche / droite | W S A D, **physiques** (Z Q S D en AZERTY) | Stick gauche | |
| Saut | Espace | A | Espace et A sont **aussi** `ui_accept` |
| Dash | Maj | RB | |
| Attaque (combo) | Clic gauche | RT | |
| Compétence | Clic droit | LT | |
| Ultime | E | Y | Y est **aussi** la relance dans l'écran |
| Tableau de bord (maintenir) | **Tab** | **View / Back** | Sert aujourd'hui aussi à ouvrir l'offre (repli) |
| Interagir | F | X | |
| Caméra | Souris | Stick droit | |
| Pause / retour (`ui_cancel`) | Échap (réservée, non remappable) | B (défaut Godot) | |
| Plein écran | F11 (réservée), Alt+Entrée | — | |
| Écran d'amélioration (fixe, non remappable) | 1 / 2 / 3, R, Entrée, flèches | A, Y, croix ←/→, stick gauche (probable) | Voir E4 |
| Tutoriel | Panneau qui lit les mêmes actions (`tutorial.json`) | | Pas de touche propre |
| Scènes de test seulement | F6, F7, F8, B, R | — | `fonderie_test.gd`, `cour_des_astres_morts.gd`, absentes d'une vraie partie |

**Libres** : clavier C, Q (physique, A en AZERTY), X, V, G, Z (W en AZERTY), clic molette, molette, boutons
latéraux de souris. Manette : **LB**, croix (4 directions), L3, R3, Menu / Start.

**Tab est-il libre ?** Non. Tab est le tableau de bord, qu'on **maintient**. On pourrait faire « appui court = offre,
appui long = tableau de bord », mais cela retarde l'affichage du tableau de bord (il faut attendre le seuil) et cela
cause des erreurs au moment le plus tendu. Je déconseille de partager Tab.

**Proposition (nouvelle action `open_offer`, remappable, groupe « Interface »)**

| | Clavier / souris | Manette | Pourquoi |
|---|---|---|---|
| **Ouvrir la réserve** (`open_offer`) | **C** | **LB** | C est libre, au même endroit en AZERTY et en QWERTY, et facile à retenir (« C » comme cartes ou choisir). L'index y va depuis D sans lâcher W. LB est le **seul bouton d'épaule libre** : on l'atteint avec l'index sans lâcher les deux sticks. Limite assumée : l'index quitte D (droite) environ 0,2 s. C'est acceptable parce que l'ouverture se fait au moment choisi par le joueur, pas par réflexe, et une seule fois par série d'offres (la prise se fait ensuite au clic molette ou par 1 / 2 / 3). **Souris 4 est liée aussi par défaut** (deux touches pour la même action) : qui a ce bouton n'a jamais à lâcher D. |
| **Changer de carte** (`offer_prev` / `offer_next`, nouvelles actions remappables) | **Molette** (ou 1 / 2 / 3 en accès direct) | **Stick droit ←/→** et **croix ←/→** pendant que l'offre est ouverte | La molette ne gêne ni le déplacement ni la visée. À la manette, la souris restant capturée (règle 5), `gamepad_look` redevient actif (`local_input.gd`, lignes 39 à 42) : sans précaution, le stick droit tournerait la caméra **et** changerait de carte. Donc, en multijoueur, les actions `look_*` sont **suspendues** tant que l'offre est ouverte (la caméra souris, elle, continue). Zone morte 0,5 ; un geste = une carte (réarmement quand le stick revient sous 0,3) ; maintien de 0,4 s = défilement d'une carte toutes les 0,25 s. |
| **Prendre la carte sélectionnée** | **C de nouveau** ou **clic molette** ; 1 / 2 / 3 prennent directement | **LB de nouveau** | Une seule touche pour ouvrir puis valider : « LB, je regarde, LB ». Le verrou de 0,5 s empêche qu'un double appui prenne une carte par réflexe. |
| **Relancer** (`offer_reroll`, nouvelle action remappable) | **R maintenu 0,5 s** | **Croix haut maintenue 0,5 s** | On ne relance pas en plein réflexe, donc lâcher un instant le stick gauche est acceptable. Le maintien évite la relance par accident (diagonale sur la croix, R voisine de E). Cela libère Y, qui reste l'Ultime (corrige E4). |
| **Plus tard** (remettre en attente) | Échap | B | B est déjà `ui_cancel`. Quand l'offre est ouverte, elle l'intercepte avant le menu pause. |

**Naviguer à la manette sans arrêter de bouger** : c'est **possible**. Le stick gauche se déplace, LB ouvre, le stick
droit choisit et LB valide. Les gâchettes (attaque, compétence) et RB (dash) restent actifs. On perd seulement la
caméra libre le temps du choix (2 à 5 s visés), parce que le stick droit sert à choisir et que `look_*` est suspendu. On ne peut pas éviter cette
perte sans ajouter des boutons. Pour l'atténuer, la caméra se recentre doucement derrière le héros pendant l'offre. Au
clavier et à la souris, **on ne perd rien**.

**Hors du combat**, la croix ←/→ et A restent valables en solo, où le jeu est en pause et où rien n'entre en conflit.

À déclarer dans `settings_model.gd` et dans l'ADR-0010 : `open_offer` (C et Souris 4 / LB), `offer_reroll`
(R / croix haut, maintien), `offer_prev` et `offer_next` (molette / stick droit et croix ←/→). Ces actions sont
**contextuelles** : elles n'existent que pendant l'offre. Les 1 / 2 / 3 restent fixes comme aujourd'hui.

#### Maquette

**Indicateur HUD (bas gauche, au-dessus des relances), or = récompense**

```
 Normal :          ◆ OFFRE ×1   [C]           (manette : ◆ OFFRE ×1   [LB])
 Boss en attente : ★ OFFRE ×2   [C]   dont 1 de boss
 3 ou plus :     ┏━━━━━━━━━━━━━━━━━━━━━┓
                 ┃ ◆ OFFRES ×3    [C]  ┃   ← cadre plus grand, pulse toutes les 10 s
                 ┗━━━━━━━━━━━━━━━━━━━━━┛
   Relances : 2
```
Une nouvelle offre provoque un éclat doré et un son court. L'information passe aussi par la forme (◆ ★) et le chiffre,
jamais par la couleur seule.

**Surimpression en multijoueur (tiers bas, sans voile)**

```
┌──────────────────────────────── écran de jeu (combat visible) ────────────────────────────────┐
│                                                                                                │
│                                   (centre libre, réticule)                                     │
│                                                                                                │
│                         NIVEAU 7  (1/3)              ◆ en attente après : 2                    │
│   ┌──────────────┐   ┏━━━━━━━━━━━━━━━━━━━━━━━━━━┓   ┌──────────────┐                          │
│   │ RARE         │   ┃ ◇ LÉGENDAIRE    [Nouveau] ┃   │ COMMUN  ×2→×3│                          │
│   │ Braise vive  │   ┃ Lame boomerang            ┃   │ Plaque       │                          │
│   │ [1]          │   ┃ Lame : 1 → 3 lames        ┃   │ [3]          │                          │
│   └──────────────┘   ┃ Attaque · Compétence      ┃   └──────────────┘                          │
│                      ┃ [2]                       ┃                                             │
│                      ┗━━━━━━━━━━━━━━━━━━━━━━━━━━┛                                             │
│     Molette : changer · C / clic molette : prendre · R maintenu : relancer (2) · Échap : plus tard│
│   ♥■■■■■■■■■■■□□□  Niv. 7  ▬▬▬▬▬▬▬▬▬▬▬▬           [Maj] [Clic D] [E]                          │
└────────────────────────────────────────────────────────────────────────────────────────────────┘
 Manette : « Stick droit : changer · LB : prendre · ✚↑ maintenu : relancer (2) · B : plus tard »
 Pendant le verrou : cartes grisées, ligne d'aide « … » (sans « arrête de cliquer », puisque l'attaque ne bloque plus).
```
Textes d'au moins 18 px à 1080p. La rareté se lit par un libellé **et** une forme de cadre. La surimpression suit
l'échelle de l'interface (`ui_scale`) et l'opacité du HUD.

**Solo (inchangé)** : même contenu, mais centré et en grand, avec le voile et la pause.

#### En solo

| | Garder la pause immédiate (actuel) | Ouverture à la demande **avec** pause | Comme en multijoueur (sans pause) |
|---|---|---|---|
| Avantages | Lecture calme des cartes : le solo est l'endroit où l'on apprend les objets. Aucun risque. Déjà fait et testé (CA-01). | Le joueur choisit son moment. Pas d'abus, puisque Échap met déjà en pause à tout moment. | Le rythme ne s'arrête jamais. C'est un bon entraînement au multijoueur. Un seul comportement à apprendre. |
| Inconvénients | Coupe le rythme toutes les 70 à 90 s. Les joueurs du multijoueur ont deux habitudes différentes. | Une règle de plus. Le débutant peut oublier ses offres. | Plus dur pour les débutants, contraire à Game Concept OQ1 (« en solo, la pause est conservée »). |

**Recommandation** : **garder la pause immédiate par défaut en solo**, ce qui respecte la décision déjà écrite dans
Game Concept OQ1. Plus tard (tranche verticale), ajouter dans *Options > Jeu* un réglage « Choix des améliorations en
solo : Immédiat avec pause (défaut) / En jeu sans pause ». Le second mode reprend exactement les règles du
multijoueur, pour ceux qui veulent s'entraîner. En solo, les nouvelles touches (C / LB) restent utiles : elles rouvrent
une offre remise en attente.

> **Décision appliquée (2026-11-21, plan E05b)** : la touche officielle pour ouvrir des offres en attente est
> `open_offer` (C, Souris 4 / LB) **partout, solo compris**. Tab redevient le seul tableau de bord : l'ancien repli
> « Tab ouvre l'offre s'il y en a une » (et l'indicateur « [Tab] ») disparaît. En solo, l'écran s'ouvre toujours seul avec
> la pause : C ne sert qu'à rouvrir une offre restée en attente, et l'indicateur affiche la touche liée.

#### Cas limites

| Cas | Résolution proposée |
|---|---|
| **Mort pendant le choix** (offre ouverte) | La surimpression reste ouverte et passe en grand : le héros est mort, plus besoin de voir le combat. Le délai de réapparition continue de courir en multijoueur (règle 9). À la réapparition, la surimpression compacte revient si le choix n'est pas fait. |
| **Mort avec une réserve** | Ouverture automatique (existe), toutes les offres à la suite. |
| **Fin du délai de mort pendant une relance en vol** | Le serveur répond normalement. L'offre reste ouverte en surimpression après la réapparition. |
| **Récompense de boss** | Elle passe devant la file (existe), avec une étoile ★ sur l'indicateur. Rien ne s'ouvre seul pendant le combat de boss, sauf à la mort du héros (règle 4). Un héros mort quand le boss tombe voit donc sa récompense s'ouvrir aussitôt. Rappel à la fin du boss, comme pour une pause entre vagues. |
| **Montée de niveau pendant l'offre** | Le titre passe à « (1/3) » (existe). Les cartes de la nouvelle offre sont déjà tirées (règle 2). |
| **Réserve qui « déborde »** (5, 10 offres) | Pas de perte ni de choix automatique. Indicateur insistant dès 3, rappels entre les vagues. L'enchaînement permet de tout vider d'un coup. Point à surveiller en test : la durée moyenne d'une offre en réserve (télémétrie). |
| **`max_stacks` atteint entre le tirage et l'ouverture** (deux offres en réserve qui proposent le même objet unique) | Déjà prévu (Objets, Edge Cases) : la carte est grisée puis remplacée gratuitement à l'ouverture par un tirage dans `loot_reroll:<slot>`. Cela ne consomme pas de relance. |
| **Double appui ou appui pendant le verrou** | Le verrou ignore les commandes de l'écran. Le serveur refuse le second envoi (`already_resolved`, existe). |
| **Déconnexion avec une offre ouverte** | L'affichage disparaît. Côté serveur, l'offre reste **non résolue** avec les mêmes cartes. Un choix déjà reçu par le serveur est appliqué, sinon rien. Les relances déjà dépensées restent dépensées. |
| **Reconnexion** | Le joueur retrouve son emplacement, sa réserve (`open_offers(slot)`) et son indicateur (XP & niveaux, Edge Cases). Rien ne s'ouvre tout seul. |
| **Relance avec plusieurs offres en réserve** | Seule l'offre affichée change (existe). |
| **Plus de relance** | « Relancer (0) » grisé. La touche ne fait qu'un bref son de refus (existe). |
| **Fin de partie pendant l'offre** | Fermeture sans choix (existe). Le serveur annule tout (`cancel_all`). Aucune offre après la fin. |
| **Ouverture pendant un hit-stop** | L'affichage attend la fin du hit-stop (Objets, Edge Cases), au plus 0,2 s. |
| **Forge, marchand ou menu Échap ouvert pendant l'offre** | L'offre retourne en attente, puis le panneau s'ouvre (règle 13). ⚠ Aujourd'hui, `can_use_forge` refuse la forge si une offre est ouverte et à plusieurs : à changer. |
| **Tab maintenu pendant l'offre** | Le tableau de bord s'affiche et la surimpression se cache. Au relâchement, elle revient au même état. |
| **Joueur qui ouvre l'offre en PVP pour se cacher** | Rien à exploiter : pas de protection ni de ralenti, et il reste visible et touchable. |

#### Critères d'acceptation

| # | Critère (**Étant donné** / **quand** / **alors**) | Type de test |
|---|---|---|
| AM-01 | **Étant donné** une partie à 2 joueurs, **quand** le joueur 2 monte de niveau, **alors** `get_tree().paused` reste faux, la simulation avance pour les deux, et `offer_ledger.open_offers(2)` contient une offre de plus. | Intégration |
| AM-02 | **Étant donné** une graine fixe et un joueur qui monte au niveau 5, **quand** il ouvre son offre tout de suite dans la partie A et 60 s plus tard dans la partie B (même graine, mêmes choix), **alors** les 3 cartes sont identiques. | Intégration (`test_offer_draw_at_level.gd`) |
| AM-03 | **Étant donné** une offre en réserve, **quand** le joueur appuie sur C (ou LB), **alors** la surimpression s'ouvre, la souris reste capturée, et W + clic gauche continuent de déplacer le héros et d'attaquer. | Intégration + capture |
| AM-04 | **Étant donné** la surimpression ouverte depuis 0,1 s, **quand** le joueur appuie sur Maj, **alors** le héros dashe (le verrou n'absorbe que les commandes de l'écran). | Intégration |
| AM-05 | **Étant donné** la surimpression ouverte et déverrouillée, **quand** le joueur appuie sur Espace ou A, **alors** le héros saute et aucune carte n'est prise. **Quand** il appuie sur Y, **alors** l'Ultime part et le nombre de relances ne change pas. **Quand** il appuie brièvement sur R ou sur la croix haut, **alors** rien ne se passe ; après un maintien de 0,5 s, l'offre est relancée. | Intégration |
| AM-06 | **Étant donné** la surimpression ouverte à la manette, **quand** le joueur pousse le stick gauche, **alors** le héros bouge et la sélection ne change pas. **Quand** il pousse le stick droit vers la droite une fois, **alors** la sélection avance d'une seule carte et la caméra ne tourne pas (souris capturée, `look_*` suspendu). **Quand** il maintient le stick 1 s, **alors** la sélection défile (0,4 s puis une carte toutes les 0,25 s). Puis LB après le verrou prend la carte sélectionnée. À la fermeture, le stick droit tourne de nouveau la caméra. | Intégration (`test_offer_gamepad.gd`, adapter CA-07) |
| AM-07 | **Étant donné** 3 offres en réserve, **quand** le joueur prend la première, **alors** la deuxième s'affiche aussitôt avec « (2/3) ». **Quand** il appuie sur Échap, **alors** la surimpression se ferme et l'indicateur affiche « ◆ OFFRES ×2 ». | Intégration |
| AM-08 | **Étant donné** `open_offer` remappé sur V, **quand** une offre arrive, **alors** l'indicateur affiche « [V] ». Après un appui sur un bouton de manette, il affiche le pictogramme LB. | Logique (`pending_offers_text`) + capture |
| AM-09 | **Étant donné** un héros mort en coop avec 2 offres, **quand** la mort est confirmée, **alors** les offres s'ouvrent seules, et le délai de réapparition **continue de baisser** (multijoueur). **Étant donné** un héros solo dans le même cas, **alors** le délai est gelé (inchangé, CA-07 Gestion). | Logique (`MatchMath.advance_respawn`) + intégration |
| AM-10 | **Étant donné** une offre ouverte, **quand** le joueur se déconnecte puis revient, **alors** il retrouve la même offre (mêmes ids et mêmes cartes) en attente, avec ses relances restantes. | Intégration (harnais réseau) |
| AM-11 | **Étant donné** Tab maintenu avec une offre ouverte, **quand** on prend une capture, **alors** seul le tableau de bord est visible. Au relâchement, la surimpression revient avec la même sélection. | Capture |
| AM-12 | **Étant donné** une partie solo sans changement de réglage, **quand** le héros monte de niveau, **alors** le comportement actuel est conservé (ouverture immédiate, pause, CA-01). | Intégration (existant) |

#### Questions pour Juan David

1. **Touche clavier pour ouvrir la réserve** (manette : LB dans tous les cas)
   - **C, plus Souris 4 liée par défaut (Recommandé)** : libre, même place en AZERTY et en QWERTY, on garde Tab pour le tableau de bord. Défaut assumé : l'index quitte D un instant ; Souris 4 l'évite pour qui a ce bouton.
   - **Tab, appui court / appui long** : une seule touche, mais le tableau de bord apparaît plus tard et l'appui est ambigu en plein combat.
   - **Bouton latéral de souris (Souris 4)** : le plus confortable, mais tout le monde n'en a pas.
   - **Q physique (A en AZERTY)** : à portée de main, mais l'annulaire quitte la touche « gauche ».
   - **V** : même problème que C (l'index quitte D), un peu plus loin ; seul intérêt, rester à l'écart de X et C si on les réserve plus tard.
2. **Solo**
   - **Garder la pause immédiate, option « sans pause » plus tard (Recommandé)** : respecte Game Concept OQ1, le solo reste le lieu où l'on apprend les objets.
   - **À la demande, avec pause** : le joueur choisit son moment, mais c'est une règle de plus.
   - **Comme en multijoueur partout** : une seule règle, mais plus dur pour les débutants.
3. **Délai de réapparition en multijoueur pendant le choix**
   - **Ne pas le geler (Recommandé)** : 7,5 à 20 s suffisent pour choisir, et personne ne retarde l'équipe.
   - **Le geler pour ce joueur** : on choisit sans pression, mais un joueur distrait reste mort plus longtemps et l'équipe risque la défaite.
   - **Le geler au plus 5 s** : compromis, mais une règle de plus à expliquer.

### Boss en coop

| # | Règle | Statut |
|---|---|---|
| B1 | PV × `(1 + k (N − 1))` avec **`k = 1,0`** (×2 / ×3 / ×4) | code (données v116, 2026-12-04, choix délégué par Juan David après le test coop à 3 du 2026-12-03 : « la barre bouge à peine ») : avec le ciblage à la menace (B4), la coop dure 0,8 à 0,89 fois le solo. 1,35 du 2026-11-22 au 2026-12-03, 0,75 avant |
| B2 | Seuil de déséquilibre × `(1 + s (N − 1))` avec **`s = 1,0`** : `s = k`, donc autant d'étourdissements **par combat** qu'en solo (un peu plus rapprochés, le combat étant plus court) | code (données v116, 2026-12-04 ; 1,35 du 2026-11-22 au 2026-12-03, 0,5 avant) |
| B3 | Dégâts du boss inchangés par N | GDD, code — conservé (le groupe ne doit pas se faire tuer en un coup) |
| B4 | **Ciblage à la menace** (décision de Juan David du 2026-11-22 : « il faudrait plutôt que le boss change de cible en fonction de qui est le plus proche ou qui l'attire le plus plutôt que de faire chacun son tour, comme dans la plupart des grands jeux coop »). Le boss vise le héros au plus petit score `distance − 6 (a frappé dans les 3 s) − 10 × part des dégâts récents` (dégâts divisés par deux toutes les 4 s) ; il ne change de cible que pour un score meilleur de 3 m, au plus toutes les 3 s ; la garde de Brèche à moins de 8 m est prioritaire ; **la cible ne change pas de la préparation à la fin d'une attaque**. Les Élites suivent la même menace par les dégâts (6 m, demi-vie 3 s) ; les ennemis normaux gardent la règle d'origine. Remplace l'ancienne proposition « attaque lancée sur chaque héros » et la rotation « tour à tour », abandonnées | code (2026-11-22, données v35) : `target_selector.gd`, `enemy_base.gd` (`is_target_locked`, `state_values`), `bosses.json > targeting`, `enemies.json > elite.targeting` ; aucun changement dans `src/gameplay/bosses/` |
| B5 | **Attaques de groupe** : une par boss, active seulement si N ≥ 2 (tableau ci-dessous) | non retenu pour l'instant (2026-11-22) |
| B6 | Invocations du boss (Faucheurs de phase 2 du Contremaître, renforts du Recycleur, œufs de la Mère-Crachat) × `M(N)`, arrondi | non retenu pour l'instant (2026-11-22) |
| B7 | **Durée visée en coop** : 0,78 à 1,05 fois la durée solo (révisé le 2026-12-04 : la coop ne dure jamais plus que le solo ; avant, 0,9 à 1,1), solo 60 – 90 s, et 120 – 180 s pour le final, **pour chaque héros** en build moyen réel. Préalable : la parité des héros à 20 min (B10) | code, données v116 : ×0,80 à ×0,86 (moyenne des héros), ×0,81 à ×0,89 quand le plus gros DPS est visé (hypothèse F7) ; ×1,0 si les non-visés ne frappent que 60 % du temps |
| B10 | **Parité à 20 min** : à build moyen réel, le DPS de chaque héros reste entre 0,85 et 1,15 fois la moyenne des quatre (extension de la règle R7 du GDD Héros, vérifiée aujourd'hui au niveau 1 seulement). Étape à faire **avant** de régler `k` | code (2026-11-22) : ×0,92 / 0,97 / 1,08 / 1,03, `tests/balance/power_curve_test.gd` |
| B8 | Adaptation (Boss adaptatifs R8) : compteurs par héros, le contre vise l'habitude du héros le plus proche | GDD |
| B9 | Une offre épique par héros à la mort d'un boss de mi-parcours, y compris pour un héros mort à ce moment : elle entre dans sa réserve et s'ouvre aussitôt, puisqu'il est mort (règle 4 des augments) ; un héros vivant la garde en réserve | GDD R9, code (un butin par emplacement) ; proposition pour les morts |

**Comment le boss vise (code, 2026-11-22)** : `boss_base.gd` hérite de `enemy_base.gd`. À chaque tick de décision
(3 images), `enemy_base.gd` relance `_find_target()` (`TargetSelector` réglé par `enemies.json > ai.targeting` puis
`bosses.json > targeting`), sauf pendant une attaque : `is_target_locked()` lit l'état du boss (`state`, noms
`lock_states` de son enum `State` : `WINDUP`, `ACTIVE`) sans toucher au code des boss. Chaque coup reçu ajoute ses dégâts
à la menace du héros qui frappe (`record_hit`). Les attaques visent `_player` dans `_on_windup_start` de chaque boss
(inchangé).

**Qui le boss vise** : la menace (B4 ci-dessus, GDD IA F1) : le plus proche, ou celui qui lui inflige nettement plus de
dégâts, ou une Brèche en garde. Tableau d'origine des cibles par attaque (les colonnes « coop » restent des idées, non
retenues pour l'instant) :

| Boss | Attaque | Cible en solo | Cible en coop (proposition) |
|---|---|---|---|
| Contremaître | Grappin | Le héros | Le héros de plus forte menace : il arrache le DPS du groupe |
| | Marche du pilon, Moulinet | Le héros | Menace (inchangé) |
| | **Lingot partagé** (B5) | — | Cercle orange (métal en fusion) de 3,5 m posé **au centre du groupe** (point moyen des héros vivants), préavis **2,0 s**. Dégâts : 90 × multiplicateur de dégâts du créneau, de type **feu** (l'armure ne compte pas, la résistance au feu oui), **divisés** entre les héros présents dans le cercle ; chaque part est plafonnée à 60 % des PV max du héros (B3). Exemple à 20:00 (×1,4) : 126 ; à deux, 63 chacun ; seule, Demain-9 (150 PV) prend 90 et non 126 |
| Mère-Crachat | Mortier | Le héros | Chaque héros (B4) |
| | Couvée | Autour d'elle | `3 × M(N)` œufs sur un anneau de 4,5 à 12 m : il faut se répartir |
| | **Gorgée** (B5) | Aspiration | Pendant l'aspiration, les coups de face font ×2 ; un héros sur deux peut rester à l'abri derrière une flaque |
| Grand Recycleur | Presse, Griffes | Menace | Menace |
| | **Double vanne** (B5) | — | Deux vannes de 600 PV sur ses flancs. Les casser à moins de 1,5 s d'écart l'expose 4 s (dégâts reçus ×1,5) ; une seule ne fait rien |
| Astrarique | Pendule, Alignement | Lignes passant par le héros | Alignement : la droite passe par **deux** héros (il faut s'écarter) ; Pendule sur chaque héros (B4) |
| | Cadran | Quartiers | Inchangé : bon test de placement à plusieurs |

En solo (N = 1), aucune règle B4 à B6 ne s'applique : le combat reste identique à aujourd'hui.

**Phases** : aucune phase en plus. Au changement de phase, l'onde de recul touche tous les héros (GDD). Les invocations
suivent B6.

### Partage de l'XP, du butin et de l'or

| # | Règle | Statut |
|---|---|---|
| P1 | Valeur des gemmes ÷ `M(N)` ; le ramasseur et chaque allié **vivant** à moins de 15 m reçoivent la valeur entière | GDD XP R3, code (`xp_share_distance` 15, `xp_scale`) |
| P2 | Groupé, chacun gagne autant d'XP qu'en solo ; isolé, un joueur ne gagne que ce qu'il ramasse lui-même, soit environ `1/N` | Conséquence de P1 |
| P3 | **XP fantôme** : un héros mort ou en réapparition reçoit 50 % de l'XP partagée de son équipe | proposition |
| P4 | **Rattrapage** : un joueur à 2 niveaux ou plus sous la moyenne de l'équipe gagne +25 % d'XP | proposition |
| P5 | Objets : offres individuelles, tirées dans le flux `loot:<slot>`, mises en attente | GDD Objets R6, code |
| P6 | Butin et or individuels : chaque joueur voit et ramasse son propre lot | GDD Monnaies R3, code |
| P7 | **Or et probabilités de matériaux d'un ennemi ÷ `M(N)`** par joueur, comme l'XP, avec un **arrondi aléatoire** tiré dans `drops:<slot>` (F9) : en moyenne, chaque joueur reçoit exactement l'or du solo | code (2026-11-22) : `MatchServer.drop_divisor`, `DropTables.divided` ; sources `normal` et `elite` seulement (boss, primes et coffres entiers) ; quantités garanties (ferrite et matériaux d'affixe d'un Élite) aussi arrondies au hasard — corrige ⚠ A5 |
| P8 | Récompense de Faille : par héros **vivant** à la fin de la vague de Faille ; proposé : aussi pour les héros en réapparition | données (`rift`), GDD Événements ; proposition |
| P9 | **Série d'éliminations d'équipe** : toutes les éliminations de l'équipe nourrissent une seule série (écart ≤ 4 s, GDD Gestion F5) ; son bonus de dégâts (+1 % par tranche de 10, au plus +10 %) s'applique à **tous** les héros, vivants ou à terre | code (`MatchServer.register_kill`, `_apply_streak`) ; décision du 2026-11-21 (plan E07), prise faute de réponse, révisable par Juan David |
| P10 | **Bilan de fin par joueur** : l'écran de fin coop affiche les éliminations et dégâts de l'équipe, puis ceux du joueur local (coup ou élimination crédité au héros source ; un piège ou une source inconnue ne compte que pour l'équipe) | code (plan E07 : `MatchServer.player_stats(slot)`) |

> **Décision (2026-11-21, plan E07) — série d'éliminations** : on garde la **série d'équipe** du code actuel (P9) plutôt
> qu'une série par joueur. Raisons : le bonus est petit (+10 % au plus) et collectif, il récompense le jeu groupé
> (pilier coop) au lieu de pousser chacun à voler les éliminations, et il ne demande aucune donnée de plus. Une série
> par joueur reste possible plus tard (compteur par emplacement dans `MatchServer`), si les tests avec des amis montrent
> qu'un joueur porte toute la série.

**Risque qu'un joueur traîne.**

- **Isolé** : un joueur qui fait sa vie à 20 m des autres perd jusqu'à 75 % de son XP à 4 joueurs (P2).
- **Mort** : un joueur qui meurt souvent perd son délai de réapparition, jusqu'à 20 s d'une vague de 71 s, soit environ
  28 % de l'XP de cette vague.

P3 et P4 bornent l'écart à environ 2 niveaux sans récompenser l'inaction (l'XP fantôme exige d'être mort, pas absent).
Un joueur inactif depuis plus de 30 s ne reçoit ni XP partagée ni XP fantôme (proposition).

### Mort, réanimation et défaite

| # | Règle | Statut |
|---|---|---|
| M0 | ⚠ **Comportement actuel du code** : à plusieurs, `MatchServer._on_hero_died` applique les règles du solo, soit 2 vies partagées par toute l'équipe (`respawns_total()`, selon la difficulté), un délai fixe de 3 s et un seul héros en attente de réapparition à la fois (`_respawn_hero`). `MatchMath.coop_respawn_seconds` existe mais n'est jamais appelé. Un deuxième héros qui meurt pendant ce délai écrase le premier | code |
| M1 | Délai de réapparition `T(t) = min(5 + 0,5 t ; 20)` s (`t` en minutes), sans limite de vies, un délai par héros | GDD Gestion F3 seulement (à coder) |
| M2 | **États d'un héros** : *Vivant* ; *Mort* (délai en cours, stèle au sol) ; *Réapparition* = le seul tick où il revient (il compte alors comme *Vivant*). **Défaite** si, à la fin d'un tick, aucun héros connecté n'est *Vivant*, quels que soient les délais en cours. ⚠ Le GDD Gestion (CA-09) et `MatchMath.team_wiped` comptent un héros « en réapparition » comme vivant : avec des vies illimitées, la défaite deviendrait impossible | proposition (corrige le GDD Gestion) |
| M3 | **Réanimation par un allié** : un allié vivant reste 3 s à moins de 2,5 m de la stèle du mort pour le relever. Chaque coup reçu par le sauveteur **met le compteur en pause 0,5 s** (sans le remettre à zéro) ; sortir du rayon **remet le compteur à zéro**. Un seul sauveteur compte (deux alliés ne vont pas plus vite). Le mort revient avec 50 % de ses PV max et 2 s d'invulnérabilité. Le délai M1 continue en parallèle : le premier des deux l'emporte | proposition |
| M4 | La réanimation dure 1,5 s de plus à chaque réanimation déjà reçue par ce héros dans la partie, plafond 6 s | proposition |
| M5 | La stèle ne se déplace pas. La réanimation est possible pendant un boss, mais pas pendant les 1,5 s d'un changement de phase | proposition |
| M6 | Les offres en attente du mort s'ouvrent pendant sa mort, y compris pendant un boss (règle 4 des augments) | GDD |
| M7 | **Vies selon la difficulté en coop** : Normal, délai M1 + réanimation ; Difficile, délai M1 × 1,5 + réanimation ; Cauchemar (« une seule vie »), **aucune réapparition automatique** : un héros mort ne revient que si un allié le relève | proposition |

**Délai seul contre délai + réanimation.**

| Minute | Délai seul (M1) | Avec réanimation (M3, allié à 5 m) |
|---|---|---|
| 5 | 7,5 s | 5 s (2 s pour venir + 3 s) |
| 15 | 12,5 s | 5 s |
| 25 | 17,5 s | 5 s (6 s dès la 3e réanimation reçue) |

La réanimation crée le moment d'entraide qui manque à la coop : aujourd'hui, un coéquipier mort ne demande rien aux autres.

- **Risque** : le sauveteur meurt en chaîne. C'est voulu en partie ; M4 et la pause du compteur sous les coups le
  limitent.
- **Autre risque** : avec 60 ennemis, la stèle se perd. Elle s'affiche dans la couleur du joueur (voir Lisibilité) et
  apparaît au bord de l'écran.

### Synergies et rôles

**Rôles actuels** (code, données) :

| Héros | Rôle | Ce qu'il apporte au groupe aujourd'hui |
|---|---|---|
| Fantassin | Combattant | Polyvalent ; finisher qui interrompt ; marques de rouille (pour lui seul) |
| Brèche | Rempart | 165 PV, 32 d'armure, gros reculs, garde ; mais aucune provocation, et l'armure n'arrête que le physique |
| Sévère | Arcaniste | Zone (sceau, croissants, onde), reculs du cône |
| Demain-9 | Assassine | Dégâts sur cible unique, critique, soins pour elle seule (vol de vie 12 %) |

**Ce qui manque** : aucun héros n'agit sur ses alliés (aucun soin, bouclier ou bonus d'allié dans les kits ni dans le
code). Le rôle *Soutien* n'existe que dans `roles.json` (bande de stats). Aujourd'hui, la coop revient à quatre solos
dans la même arène. Il n'y a pas non plus de *Tireur*.

**Propositions** (sans nouveau héros) :

| # | Synergie | Héros | Effet |
|---|---|---|---|
| S1 | **Provocation de la garde** | Brèche | Pendant la garde des Remparts, son bonus de menace passe de 6 à 12 pour les ennemis à moins de 8 m, même sans frapper : il attire les coups. **Code (2026-11-22)** : `TargetSelector` (`guard_threat_bonus`, `guard_radius`), `player.is_guarding()` ; vaut aussi pour les boss |
| S2 | **Abri** | Brèche | Pendant la charge (Mur d'acier), les alliés dans son cône de 70° reçoivent aussi −60 % des projectiles de face |
| S3 | **Sceau partagé** | Sévère | Le finisher ou l'onde d'un allié dans le sceau le fait détoner (aujourd'hui, seulement Sévère) |
| S4 | **Rouille partagée** | Fantassin | Le finisher d'un allié arrache les marques du Fantassin à 50 % des dégâts ; le Fantassin garde le reste |
| S5 | **Marque de Demain** | Demain-9 | Une cible marquée (3 s) reçoit +10 % de dégâts de tous les alliés |

Le héros **Soutien** reste à créer (avant ou après l'Alpha coop : question Q5). En attendant, l'équipe augments peut
apporter des effets d'allié (section ci-dessus).

### Lisibilité à plusieurs

| # | Règle | Statut |
|---|---|---|
| L1 | Couleurs réservées : rouge = corps à corps ennemi, vert acide = tirs, orange = feu et explosions, bleu électrique = foudre, violet = Faille, or = récompenses ; grandes surfaces désaturées | Consignes du projet, art bible |
| L2 | Télégraphes ennemis et de boss (P1) jamais réduits, dessinés au-dessus de tout | GDD Feedback R3, code (`ReadabilityModel`) |
| L3 | Coups des alliés : ne secouent pas mon écran ; leurs effets P3 à 50 % | GDD Feedback R9 ; code : secousse seulement pour le héros local (`feedback_service.gd`) ; la réduction à 50 % reste à vérifier |
| L4 | **Effets des alliés désaturés de 40 %, sans aucune forme pleine au sol.** Les formes pleines au sol sont réservées aux télégraphes ennemis | proposition |
| L5 | **Couleur de joueur** pour le contour, le nom, la stèle et le portrait, prise hors des couleurs réservées : J1 blanc cassé `#eeeae0`, J2 vert menthe désaturé `#9fd8bf`, J3 gris-bleu `#8a9fc2`, J4 corail clair `#eda99c` (`arena_waves.json > revive.marker_colors` ; corrigé le 2026-11-21 : l'ancien rose frôlait le violet de la Faille, le cyan pâle le bleu foudre et le sable l'or des récompenses) | code : stèles, portraits, noms ; **contours** depuis le 2026-11-22 (contour par stencil sur le modèle de chaque héros, le sien compris, 3 cm, `arena_waves.json > player_outline`, `src/core/player_outline.gd` ; captures `production/qa/evidence/coop-contours-2026-11-22.png` en Compatibility et `coop-contours-forward-2026-11-22.png` en Forward+) |
| L6 | **Croissants visibles plafonnés à 6** par Sévère (au-delà, ils sont fusionnés à l'affichage, sans changer les dégâts) ; éclats et flammèches d'un allié dessinés à 50 % | proposition |
| L7 | Indicateur de cible d'Élite et de boss : petite flèche au-dessus du héros visé, à la couleur du joueur | proposition (question ouverte du GDD IA) |
| L8 | **Signal de coop** (idée retenue par Juan David le 2026-12-02 : « se coordonner en ligne sans micro, en un clic ») : « Signal » (clic molette, G, croix bas) marque ce que vise le centre de l'écran — ennemi (pointe au-dessus de la tête et cadre en coins autour du corps), objet (autel, marchand, portail, stèle, butin : losange évidé) ou sol (ralliement : fanion sur sa hampe). Couleur du joueur et étiquette « J2 · 15 m », rien au sol (L4) ; hors de l'écran, pastille au bord. Un signal par joueur (le nouveau remplace l'ancien), 5 s, effacé à la mort de l'ennemi ; un toutes les 0,6 s au plus, vérifié aussi par l'hôte. En ligne : l'invité le demande à l'hôte, qui le renvoie aux autres | code (`src/ui/hud_signals.gd`, `team_signal_rules.gd`, `NetSession.send_signal`, `hud.json > team_signal`) ; captures `production/qa/evidence/signal-coop-2026-12-02/` |

**Conflits de couleur relevés dans les données** (à corriger avant la coop) :

| Élément | Couleur | Conflit |
|---|---|---|
| Transformation Bourreau (aura permanente) | `#ff3b2f` rouge → **argent acier `#d9e2ec`** (code, 2026-11-22 ; couleur neutre, capture `production/qa/evidence/bourreau-argent-2026-11-22.png` ; un magenta `#e655d4` essayé le même jour se lisait comme le violet de la Faille ; reste proche de l'acier de Bastion `#b9c6d8`, plus sombre) | Corps à corps ennemi |
| Rareté Épique (colonne de lumière) | `#b45cff` | Violet de la Faille (`#a45cff`) |
| Rareté Légendaire | `#ffa020` | Orange feu et explosions |
| Unique | `#ff3c64` | Rouge corps à corps |
| Rareté Rare | `#3fa0ff` | Bleu électrique de la foudre |
| Rareté Super rare | `#2fe0c0` | Proche du vert acide des tirs |
| Flammes de Sévère, Reine des Braises `#ff6a2a` | orange | Pétard, Coulée, Incendiaire : plus grave à 4, car un allié Sévère inonde l'écran d'orange |
| Citadelle de Faille de Brèche `#9a6bff` | violet | Faille |

Proposition :

- les auras de héros et de transformations prennent la couleur du joueur (L5) ;
- les raretés gardent leur couleur sur la carte d'offre (convention du genre), mais leur colonne de lumière au sol est
  remplacée par un anneau blanc et or ;
- Sévère reste orange (c'est son identité), mais ses effets au sol deviennent des anneaux fins, jamais des disques.

### Modes de jeu possibles

| Mode | Principe | Coût de dev | Rejouabilité | Risques |
|---|---|---|---|---|
| **Arène coop classique** (prévu) | La partie solo à N joueurs, règles ci-dessus | Faible : réutilise tout | Celle du solo (builds, mutateurs, événements) | « Quatre solos côte à côte » si B5, M3 et S1–S5 manquent |
| **Défi à graine de la semaine** | Même graine et mêmes mutateurs pour tous, classement (temps, Failles prises) | Faible : graine, mutateurs et fin de partie existent | Bonne (nouvelle chaque semaine) | Demande un classement (système 32, Sessions & classement) |
| **Raid de boss** | 4 boss d'affilée (Contremaître, Mère-Crachat, Astrarique, Recycleur), départ au niveau 12 avec 2 offres épiques, forge entre deux boss | Moyen : les 4 boss existent ; il faut B4–B6, un départ préconstruit et une boutique | Moyenne (même liste de boss ; dépend des variantes adaptatives) | Révèle tout de suite les écarts de DPS (A4) ; à faire après la correction de la puissance |
| **Survie en horde** | Vagues sans fin, PV qui montent jusqu'à la défaite ; score = vague atteinte | Faible à moyen | Très bonne : c'est l'endroit où « devenir trop fort » est le but | Le plafond de 60 force la montée par les PV et les affixes (V4–V6) ; parties de 40 min et plus |
| **Objectifs partagés** : escorte (convoi), défense (foreuse de Vulcain), capture (zones à tenir) | Les ennemis visent aussi l'objectif ; il faut se séparer | Élevé : nouveaux comportements d'IA (cible objectif), pathfinding, interface | Bonne | Lisibilité (plusieurs fronts), équilibrage par rôle ; c'est là qu'un Soutien et un Tank prennent tout leur sens |

Ordre proposé : arène coop, puis défi à graine, puis raid de boss, puis survie, puis objectifs.

## Formulas

**F1 — Multiplicateur de nombre (GDD Vagues F7, code)** : `M(N) = 1 + m (N − 1)`, `m = 0,6`.
N = 1 → 1 ; 2 → 1,6 ; 3 → 2,2 ; 4 → 2,8.

**F2 — PV des ennemis en coop (code, 2026-11-22)** : `PV = PV_type × mult_vague(w) × H(N)` avec `H(N) = 1 + h (N − 1)`,
`h = 0,2`. Exemple : Faucheur à la vague 10, N = 4 → 30 × 6,492 × 1,6 = 311,616 PV (194,76 en solo).

**F3 — Charge par joueur (indicateur)** : `L(N) = M(N) × H(N) / N`.

| `h` | N = 2 | N = 3 | N = 4 |
|---|---|---|---|
| 0 (actuel) | 0,80 | 0,73 | 0,70 |
| 0,2 (proposé) | 0,96 | 1,03 | 1,12 |
| 0,3 | 1,04 | 1,17 | 1,33 |

Plage visée : 1,0 à 1,15. L'entraide et la réanimation rendent une charge un peu supérieure à 1 aussi facile que le solo.

**F4 — Second affixe d'Élite (code, 2026-11-22)** : `p₂(N) = clamp(0,25 × (N − 2) ; 0 ; 1)` (le maximum de la coop, N = 4,
donne 0,5). `WaveComposer.second_affix_chance`.

**F5 — PV des boss (GDD F4, code)** : `PV = PV_créneau × (1 + k (N − 1))`, `k = 1,0` (données v116, 2026-12-04 ; 1,35 en
v28, 1,0 en v27, 0,75 avant). Exemple : boss de 10:00 à N = 2 → 11 500 × 2 = 23 000.

**F6 — Déséquilibre (GDD F2, code)** : `seuil = 100 × (1 + s (N − 1))`, `s = 1,0` (données v116 ; 1,35 en v28, 1,0 en v27, 0,5 avant).
À temps de frappe égal, la fréquence d'étourdissement relative au solo vaut `N / (1 + s (N − 1))` ; avec F7 (un seul
héros visé), elle vaut `N × u(N) / u₁ / (1 + s (N − 1))` : 1,17 à 1,25 avec `s = 1,0`, 1,0 à 1,01 avec `s = 1,35`.

**F7 — Temps de frappe en coop (hypothèse de calibrage)** : `u(N) = (u₁ + u₂ (N − 1)) / N`, avec `u₁ = 0,6` pour le héros
visé et `u₂ = 0,8` pour les autres. Le `k` qui garde la durée solo vaut `(N × u(N) / u₁ − 1) / (N − 1)` = **1,33**. Avec
B4 (chaque héros visé), `u₂` revient vers 0,6, et `k = 1,0` suffit. Retenu le 2026-11-22 : `k` = `s` = 1,35, car le
ciblage reste sur un héros à la fois (B4 = ciblage à la menace, décision de Juan David) ; avec le plus gros DPS de
l'équipe visé, ×1,01 à ×1,03 le solo.

**F8 — Quantité d'une attaque ciblée par héros (ancienne proposition B4, non retenue le 2026-11-22)** : `q_héros = q` si N = 1, sinon `ceil(0,6 × q)`.
Exemple : Mortier phase 2 (8 crachats), N = 3 → 5 crachats sur chacun des 3 héros.

**F9 — Or et matériaux par joueur en coop (code, 2026-11-22, P7)** :

- `x = or_solo / M(N)` ; `or_joueur = ⌊x⌋ + 1` si un tirage uniforme `u` du flux `drops:<slot>` vaut moins que
  `x − ⌊x⌋`, sinon `⌊x⌋` ;
- `p_matériau_joueur = p_solo / M(N)`.

Un arrondi fixe ne marche pas : un Faucheur rapporte `ceil(1 + 0,04 w) = 2` or des vagues 1 à 24, et
`max(1, round(2 / M))` donne 1 à toute N ≥ 2, soit 0,8 / 1,1 / 1,4 fois l'or du solo à N = 2 / 3 / 4. Avec l'arrondi
aléatoire, l'espérance vaut exactement `or_solo / M(N)`. Exemple : Faucheur, vague 10, N = 4 → x = 0,714 → 1 or avec 71 %
de chances, 0 sinon (2 aujourd'hui).

**F10 — Réanimation (proposition, M3, M4)** :

- `durée = min(3 + 1,5 × r ; 6)` s, où `r` = réanimations déjà reçues par ce héros dans la partie ;
- chaque coup reçu par le sauveteur ajoute 0,5 s de pause (le compteur ne baisse pas pendant ce temps) ; sortir du rayon
  de 2,5 m remet le compteur à zéro ; un seul sauveteur compte ;
- PV au retour = 50 % des PV max ;
- invulnérabilité de 2 s.

Exemple : 3e réanimation → 6 s.

**F11 — XP fantôme et rattrapage (proposition, P3, P4)** :

- héros mort : `XP = 0,5 × XP partagée de l'équipe` ;
- `bonus = +25 %` si `niveau_moyen_équipe − niveau ≥ 2`.

**F12 — Rendements décroissants (code, 2026-11-22, solo et coop)** : `StatBlock.soft_capped`, `StatBlock.haste_factor` ;
`stats.json > <stat>.soft_cap` et `kind: "haste"` (recharges de compétence, de dash et d'attaque). La fiche du héros
affiche la valeur réelle et une ligne « Rendements décroissants » (négative) dans le détail ; les cartes montrent
« avant → après » en valeur réelle (recharges en secondes : `production/qa/evidence/carte-offre-valeur-reelle-2026-11-22.png`).

- **Stats offensives** : sur la couche `add` de `damage_mult`, `attack_speed_mult` et `skill_damage_mult`, la somme des
  bonus `S` devient `S_eff = S / (1 + S / K)`. `S` compte **tous** les bonus de cette couche : objets, bonus de niveau
  (`level_bonus_damage_add` = 0,015 par niveau, soit +0,3 au niveau 21), forge, transformations, Anomalie de Rage. Les
  simulations de F13 ont été faites ainsi.

  | Stat | `K` | S = 1 | S = 2 | S = 4 | Limite quand S grandit |
  |---|---|---|---|---|---|
  | Dégâts | 3 | +0,75 | +1,2 | +1,71 | +3 |
  | Vitesse d'attaque | 1,5 | +0,6 | +0,86 | +1,09 | +1,5 |
  | Compétence | 3 | +0,75 | +1,2 | +1,71 | +3 |

  La couche `mult` (Uniques, Cœur maudit) n'est pas touchée.
- **Recharges en « hâte »** (comme la hâte des compétences de LoL) : `recharge = base × Πmult / (1 + R)`, où `R` est la
  somme des réductions. Exemple : −0,48 et −0,62 → R = 1,1 → recharge × 0,48, au lieu du plancher ×0,3 (le plancher de
  0,3 reste). Conséquence d'affichage : une carte « −48 % » seule ne donne plus que × 0,68 (1 / 1,48). La carte doit donc
  afficher la **recharge résultante en secondes** (« Lame : 4,0 s → 2,7 s »), pas le pourcentage brut.

**F13 — Effet des freins sur le DPS à 20 min** (simulation ; optimisé / moyen réel) :

| Variante | Fantassin | Brèche | Sévère | Demain-9 |
|---|---|---|---|---|
| Actuel (code) | 2 635 / 1 626 | 2 623 / 1 581 | 4 685 / 2 600 | 5 671 / 3 049 |
| 1 Unique par partie | 1 989 / 1 237 | 2 183 / 1 447 | 4 020 / 2 666 | 4 947 / 2 893 |
| Faille : offre rare ou mieux | 2 003 / 1 110 | 1 934 / 1 063 | 3 349 / 2 079 | 3 855 / 2 237 |
| Hâte seule | 2 468 / 1 496 | 2 439 / 1 473 | 4 581 / 2 402 | 4 829 / 2 958 |
| Rendements décroissants seuls (K = 3 / 1,5 / 3) | 1 531 / 996 | 1 561 / 1 011 | 2 422 / 1 378 | 3 366 / 1 834 |
| 2 exemplaires max par effet | 2 596 / 1 625 | 2 516 / 1 570 | 4 659 / 2 590 | 5 368 / 2 974 |
| **Lot A** : rendements + hâte + effets ≤ 2 + 1 Unique | **879 / 674** | 1 101 / 819 | 1 601 / 1 208 | 1 896 / 1 557 |
| Lot B : lot A + Faille rare ou mieux | 806 / 531 | 980 / 611 | 1 273 / 1 040 | 1 630 / 1 137 |

Le lot A divise le DPS optimisé par 3 et le moyen réel par 2,4. Il rapproche l'optimisé du moyen (ratio de 1,6 à 1,3) et
ramène le Fantassin réel près du modèle de calibrage des boss (562 DPS à 20:00).

**Mais le lot A creuse l'écart entre héros** : le rapport Demain-9 / Fantassin en moyen réel passe de 1,88 à 2,31.
Durées de boss avec le lot A, en secondes, 10:00 / 20:00 / final (DPS à 10,5 / 20,5 / 26 min) :

| Build | Fantassin | Brèche | Sévère | Demain-9 |
|---|---|---|---|---|
| Moyen réel, lot A | 42 / 54 / 109 | 40 / 45 / 97 | 30 / 30 / 55 | 23 / 24 / 51 |
| Moyen réel, lot A, sans forge (coop dans le code actuel) | 48 / 65 / 128 | 45 / 51 / 110 | 36 / 40 / 74 | 25 / 27 / 59 |
| Moyen du test, lot A | 70 / 116 / 212 | 62 / 99 / 191 | 50 / 78 / 144 | 36 / 57 / 108 |

Le build du test sortirait de sa cible (116 s au lieu de 60 à 90 s pour le Fantassin à 20:00), et Demain-9 resterait
deux fois trop rapide. D'où l'ordre imposé : lot A, puis parité des héros à 20 min (B10), puis réglage des PV des boss
et de `k`. **Fait le 2026-11-22** dans cet ordre (lot B : lot A + Faille « rare ou mieux ») ; chiffres finaux mesurés par le
modèle du jeu dans A6.

**F14 — Pause à plusieurs et horloge de rythme (code, données v41, 2026-11-22 ; règle commune 8)** :
`fin de la pause = t ≥ T_base et (aucun joueur occupé ou t ≥ T_max)`, avec `t` le temps depuis le début de la pause,
`T_base = max(coop_break.base ; rift.decision_time si une Faille attend)` = 12 s, `T_max = coop_break.hold_max` = 45 s,
« occupé » = vivant, présent, forge, étal ou offre ouvert (`MatchServer.break_busy_slots`). En solo, `T_base = break_time` = 8 s
et rien n'attend. **Horloge de rythme** : `t_rythme = (tick − bonus) / 60`, où `bonus` compte les ticks de pause à
plusieurs au-delà de `break_time` (`MatchServer.pace_clock`). Elle remplace l'horloge brute pour `max_alive(t)`, la valeur
de l'XP, les boss à l'heure, l'enrage, la limite de temps, le délai de réapparition et la durée comptée par la
méta-progression. Exemple : 20 pauses de 25 s en moyenne → 20 × (25 − 6) = 380 s retirées ; une partie complète de 21 min
de combat atteint le boss final à la même heure de rythme qu'en solo, et non 6 min 20 plus tard (avant l'enrage de 30 min).

## Edge Cases

- **Un joueur part en pleine vague** : la vague en cours garde sa composition (V7). Le boss garde ses PV d'apparition.
  La vague suivante se compose avec le N réduit après 60 s de déconnexion. Son héros reste invulnérable et passif 60 s
  (ADR-0015).
- **Un joueur arrive en cours de partie** : pas en Alpha, l'entrée se fait dans le salon seulement (proposition).
- **Le jeu d'un invité plante ou est tué en pleine partie** (code, 2026-11-22) : pendant la partie, son poste garde un
  billet de retour (`user://net/rejoin.json` : adresse de l'hôte, emplacement, secret, dernier signe de vie toutes les
  5 s). Relancé, il rejoint la même adresse : dans le délai de grâce (60 s depuis la coupure vue par l'hôte), il
  reprend SA place. Son jeu recharge l'arène, reçoit l'état de son héros (objets dans l'ordre, niveau, PV, jauge), les
  mutateurs, puis l'image complète du monde ; son héros reste immobile et invulnérable chez l'hôte jusque-là (au plus
  2 × `ready_timeout_s`). Le héros choisi au menu après la relance est ignoré : la place garde son héros. Un essai qui
  arrive avant que l'hôte ait vu la coupure (au plus 15 s) garde le billet : connexion refusée (« Ta place t'attend
  encore… ») ou, si l'hôte accepte déjà des connexions, refus « rejoin_busy » ; jamais d'expulsion de l'ancienne
  liaison sur la seule foi du secret. Il suffit de réessayer. Le billet vaut `reconnect_grace_s` + `timeout_max_ms` +
  `rejoin_ticket_period_s` (80 s) depuis le dernier signe de vie ; l'hôte reste juge. Une seconde instance du jeu sur
  le même PC (profil en lecture seule) ne garde pas de billet. Ses gains de méta reprennent **la même partie** : comptés une seule fois à la fin (sans
  billet, ils seraient comptés au lancement en défaite, puis une seconde fois à la fin). Place plus gardée : refus
  « bad_rejoin », billet effacé, progression d'avant l'arrêt comptée en défaite. Fermer le jeu normalement (Échap >
  Quitter, croix de la fenêtre) est un départ : pas de retour.
- **Mutateurs chez l'invité** (code, 2026-11-22) : l'invité ne tire jamais de mutateurs ; ceux de l'hôte arrivent avec
  « go » (bandeau, ambiance de la Nuit Néon, fiche du héros). Leurs crochets de jeu (soin à l'élimination…) restent à
  l'hôte. Avant ce jour, l'invité jouait une Nuit Néon tout éclairée et sans bandeau.
- **Toute l'équipe tombe sauf un héros qui réapparaît au même tick** : pas de défaite, la réapparition est résolue
  d'abord et ce héros compte comme *Vivant* (M2). Un héros mort dont le délai court encore, ou une stèle en cours de
  réanimation, ne compte pas comme vivant.
- **Deux héros meurent pendant le délai l'un de l'autre** : chacun a son propre délai (M1). ⚠ Le code actuel n'en gère
  qu'un (`_respawn_hero`) : le second écrase le premier.
- **Le sauveteur meurt pendant la réanimation** : la progression est perdue, et une deuxième stèle apparaît.
- **Réanimation sous une explosion de Pétard** : l'explosion touche le sauveteur, son compteur se met en pause 0,5 s,
  et le relevé ne revient pas encore (aucune invulnérabilité avant la fin).
- **Boss qui arrive alors que tous sont morts** : son entrée est retardée (GDD Boss) ; une réanimation en cours continue.
- **Lingot partagé avec un seul héros vivant en coop** : le boss ne lance pas cette attaque. **Un seul héros dans le
  cercle alors que d'autres sont vivants** : il prend la part entière, plafonnée à 60 % de ses PV max (jamais de mort en
  un coup, B3).
- **Double vanne avec un seul héros vivant** : une seule vanne suffit (repli solo).
- **Mutateur Double Boss en coop** : l'échelle coop s'applique une seule fois, sur chaque boss (GDD Mutateurs, code).
- **Horde à N ≥ 2** : le plafond vaut 60 tout de suite. V4 et V5 suffisent ; pas d'autre bonus.
- **Faille ouverte, puis un joueur meurt pendant la vague de Faille** : il reçoit la récompense à sa réapparition (P8,
  proposition).
- **Deux Fantassins** : chacun ne voit que ses propres marques. Avec S4, l'autre arrache à 50 % (pas de double arrachage).
  (code depuis le plan E07 pour la première phrase : un état de marques par Fantassin, `rust_mark_state.gd` ; S4 reste
  une proposition). **Fantassin invité en ligne** (code, 2026-11-22) : l'hôte lui envoie les changements de SES marques
  au rythme des instantanés (`src/net/mark_mirror.gd`) ; elles s'affichent sur ses répliques et ne tombent que quand
  l'hôte les fait tomber. Avant ce jour, un invité Fantassin ne voyait aucune marque.
- **Joueur inactif (plus de 30 s sans entrée)** : il ne reçoit ni XP partagée ni XP fantôme ; il compte toujours dans N
  (sinon le groupe serait puni deux fois).
- **Offres en attente à la fin de la partie** : perdues, comme en solo (GDD Objets R10).
- **Rendements décroissants et malus** : une somme `S` négative (malédiction) reste linéaire (F12 ne touche que les
  bonus).
- **Forge en coop** : chaque joueur vivant ouvre sa propre forge entre les vagues ; un joueur mort ne peut pas l'ouvrir ;
  les rangs restent par joueur (règle commune 6). Ni le Forgeron, ni le Marchand, ni le menu pause n'arrêtent la partie :
  le héros reste vulnérable pendant qu'un écran est ouvert (code, plan E06a).
- **Un joueur abandonne** (menu pause) : il quitte la partie seul ; sa stèle et ses offres en réserve disparaissent, son
  héros est retiré et n'est plus compté dans N à la vague suivante (départ volontaire : pas de délai de grâce). Les
  autres continuent ; s'il était le dernier joueur connecté, défaite « abandon » (code, plan E06b ; GDD Gestion R11).
  Le départ de l'hôte (fin propre pour tous, Q7) relève du réseau (E27).
- **Deux joueurs au même point d'intérêt** (Autel, Marchand, Faille) : c'est la trame du héros qui appuie sur Interagir
  (bit `INTERACT`) qui déclenche, pour son emplacement ; l'allié n'est engagé à rien. Deux appuis au même tick sont
  traités par emplacement croissant : la Faille est ouverte par le plus petit (code, plan E06b).
- **Marchand Louche en coop** : chaque joueur a **son propre étal**, tiré pour son héros (flux `merchant:<emplacement>`),
  payé par son portefeuille ; acheter ne retire rien à l'étal d'un allié (règle anti-sabotage du concept : on ne vole pas
  un objet à un coéquipier). L'étal se ferme si le héros s'éloigne ou tombe, et le serveur refuse un achat de loin.
  Le solo garde son étal unique tiré dans `events` (code, plan E06b, relecture G1).
- **Menu ouvert en coop** (pause, Forgeron, Marchand) : le jeu continue mais le héros local ne reçoit **aucune commande**
  tant que le menu est ouvert (ni déplacement, ni attaque, ni Interagir) ; le Forgeron se ferme au début de la vague ou
  à la mort du héros (code, plan E06a, relecture G1). La bande d'offres, elle, laisse jouer (règle 9 des augments).
- **Cauchemar en coop, toute l'équipe morte sauf un** : les morts ne reviennent que relevés (M7) ; si le dernier tombe,
  défaite à la fin du tick.

## Dependencies

**En amont** (ce GDD les lit) : Vagues & apparitions (F1, F3, F5, F7), Boss scriptés (F2, F4), Boss adaptatifs (R8),
XP & niveaux (R3, F1), Objets & raretés (R6, R9, R14), Monnaies & matériaux (R3), Gestion de partie (R6, F3), IA ennemie
(F1, affixes), Héros & compétences (rôles, R7), Combat & dégâts (R9, F1), Stats & modificateurs (F1, F2), Feedback &
juice (R3, R9), Événements aléatoires (Faille, Autel) ; ADR-0006, ADR-0012, ADR-0015.

**En aval** : Réseau multijoueur (22), HUD de combat (portraits, stèles, offres en attente), Écran d'amélioration (offres
sans pause), Sessions & classement (défi à graine).

**À rendre bidirectionnel** (hors du périmètre de ce document, aucun autre fichier n'a été modifié) :

- ajouter une référence à `multijoueur-pve.md` dans les GDD ci-dessus, et une ligne dans `design/gdd/systems-index.md` ;
- **Gestion de partie** : F3 n'est pas codé (M0) ; R8 et F2 (« délai gelé tant qu'une offre est ouverte ») sont
  contredits en multijoueur par la règle 9 des augments ; CA-09 et `team_wiped` (« Réapparition compte comme en vie »)
  sont à remplacer par M2 ; les vies de Cauchemar en coop sont à écrire (M7) ;
- **Vagues & apparitions** : R12, CA-11 et le tableau des réglages (+12 % par vague) sont périmés face à F1b (0,58 et terme
  au carré) ; le « 49 % » de F1b date d'avant le 2026-11-15 ; ajouter H(N) et l'empilement avec la difficulté ;
- **Objets & raretés** : R9 (un Unique par partie) codé le 2026-11-22 ; R4 (`uniques:<slot>`) codé au plan E05a ;
- **Monnaies & matériaux** : préciser la division par M(N) (P7) et la forge par emplacement ;
- **Héros & compétences** : combo du Fantassin 22 contre 34 et recul 12 contre 14 (données) ; R7 à étendre à 20 min (B10) ;
- **Stats & modificateurs / Combat** : `effective_health` compte l'armure contre tous les types de dégâts, `resolve_damage`
  seulement contre le physique ;
- **Boss scriptés** : F4 et F2 (`k`, `s`), B4 à B6, B10.

## Tuning Knobs

| Réglage | Fichier > clé | Valeur | Plage sûre | Effet |
|---|---|---|---|---|
| `m` (nombre d'ennemis) | `arena_waves.json > coop_scale_per_player` | 0,6 | 0,4 – 0,7 | Densité ; au-delà de 0,7, plafond de 60 atteint trop tôt |
| `h` (PV ennemis) | `arena_waves.json > coop_health_per_player` (code, 2026-11-22) | 0,2 | 0,1 – 0,3 | Charge par joueur F3 |
| `p₂` (second affixe) | `arena_waves.json > coop_second_affix_per_player` (code, 2026-11-22) | 0,25 | 0 – 0,35 | Menace des Élites |
| Contres de build | `enemies.json > elite.affixes.<id>` *(nouveaux)* | 5 affixes | — | Variété, réponse aux builds |
| `k` (PV boss) | `bosses.json > coop.health_per_extra_hero` | **1,0** (v116 ; 1,35 en v28, 1,0 en v27, 0,75 avant) | 0,9 – 1,35 | Durée des boss en coop |
| `s` (déséquilibre) | `bosses.json > coop.stagger_per_extra_hero` | **1,0** (v116 ; garder `s` = `k`) | 0,8 – 1,4 | Étourdissements par combat |
| PV des boss | `arena_waves.json > modes.complete.mid_boss_health`, `bosses.json > grand_recycleur.health` | 11 500 / 30 500 / 94 000 (7 800 / 22 000 / 60 000 avant le 2026-11-22) | ±10 % | Durée solo du build moyen réel (A6) |
| Part par héros (ancienne B4, non retenue) | `bosses.json > coop.targeted_share` *(non créée)* | — | — | — |
| Ciblage à la menace (B4) | `bosses.json > targeting` : `damage_threat_bonus`, `damage_half_life`, `switch_margin`, `switch_cooldown`, `lock_states` ; `enemies.json > elite.targeting` (2026-11-22, v35) | boss 10 m / 4 s / 3 m / 3 s / WINDUP + ACTIVE ; Élites 6 m / 3 s | 6 – 14 m / 2 – 6 s / 2 – 4 m / 2 – 4 s | Qui le boss attaque ; stabilité de la cible |
| Partage d'XP | `progression.json > xp_share_distance` | 15 m | 12 – 20 | Obligation de rester groupés |
| XP fantôme / rattrapage | `progression.json > xp_dead_share`, `xp_catchup_levels`, `xp_catchup_bonus` *(nouvelles)* | 0,5 / 2 / 0,25 | 0,3 – 0,7 / 2 – 3 / 0,15 – 0,35 | Écart de niveaux |
| Or par joueur en coop | `currencies.json > coop_divide_by_scale`, `coop_divided_sources` (code, 2026-11-22) | vrai ; `normal`, `elite` | — | Inflation de la forge et du Marchand |
| Réanimation | `arena_waves.json > revive` *(nouveau bloc)* : `time`, `time_growth`, `time_max`, `radius`, `health`, `invuln` | 3 / 1,5 / 6 / 2,5 / 0,5 / 2 | 2 – 4 s ; 2 – 3 m ; 0,3 – 0,6 | Valeur de l'entraide |
| Délai de réapparition | (Gestion de partie F3) `5 + 0,5 t`, plafond 20 | — | plafond 15 – 25 | Coût d'une mort |
| Rendements `K` | `stats.json > <stat>.soft_cap` (code, 2026-11-22) | 3 / 1,5 / 3 | 2,5 – 5 / 1,2 – 2 / 2,5 – 5 | Plafond de puissance (solo aussi) |
| Hâte | `stats.json > skill_cooldown_mult.kind = "haste"`, idem pour le dash et l'attaque (code, 2026-11-22) | — | — | Recharges sans mur |
| Uniques par partie | `loot_items.json > unique_generator.max_per_match` (code, 2026-11-22) | 1 | 1 – 2 | Puissance multiplicative |
| Rareté de la Faille | `arena_waves.json > rift.reward_min_rarity` | **rare** (épique avant le 2026-11-22) | rare – épique | Offres hors niveau |
| Effets empilables | `loot_items.json > items.<id>.max_stacks` ; `stats.json > crescent_count_add.max`, `shard_count_add.max`, `ember_count_add.max` (code, 2026-11-22) | 2 ; 6 / 10 / 4 | 2 – 3 ; 4 – 8 | DPS et lisibilité |
| Parité des héros (B10) | `loot_items.json > hero_affinity` ; `heroes/fantassin.json > passive.rip_damage_per_mark` ; `heroes/severe.json > skill.ember_damage` (2026-11-22) | voir A6 ; 12 (8 avant) ; 7 (9 avant) | parité 0,85 – 1,15 | DPS à 20 min sans changer le niveau 1 (R7) |
| Croissants visibles | `heroes/severe.json > orbit.max_visible` *(nouvelle)* | 6 | 4 – 8 | Lisibilité |
| Provocation de la garde | `enemies.json > ai.targeting.guard_threat_bonus`, `guard_radius` (code, 2026-11-22) | 12 ; 8 m | 8 – 16 ; 6 – 10 m | Rôle de tank de Brèche |
| Forge par joueur | `forge.json > per_slot` *(nouvelle)* | vrai | — | Puissance comparable au solo en coop |
| Lingot partagé | `bosses.json > contremaitre.attacks.shared_ingot` *(nouveau)* : `damage`, `windup`, `radius`, `share_cap` | 90 / 2,0 s / 3,5 m / 0,6 | 70 – 110 / ≥ 2 s / 3 – 4 m / 0,5 – 0,7 | Coopération forcée sans mort en un coup |
| Miroir | `enemies.json > elite.affixes.miroir` *(nouveau)* : `chance`, `cooldown`, `max_health_cap` | 1/3 / 0,5 s / 0,1 | — | Contre des builds à projectiles |
| Réanimation sous les coups | `arena_waves.json > revive.hit_pause` *(nouvelle)* | 0,5 s | 0,3 – 1 | Risque du sauveteur |
| Durée minimale de vague (tempo, facultatif) | `arena_waves.json > wave_min_duration` *(nouvelle)* | absente | 25 – 35 s | Durée totale de la partie |
| Pause à plusieurs (règle commune 8) | `arena_waves.json > coop_break.base`, `coop_break.hold_max` (code, v41, 2026-11-22) | 12 s / 45 s | 8 – 20 s / 20 – 60 s | Temps pour les offres et la forge ; au-delà de 60 s, un joueur absent bloque l'équipe trop longtemps |

## Acceptance Criteria

*Tests dans `tests/unit/coop/`, `tests/integration/coop/` et `tests/balance/`. Rédigés pour être vérifiés par un QA.*

| # | Couvre | Critère (**Étant donné** / **Quand** / **Alors**) | Type |
|---|---|---|---|
| CA-01 | F1, V2 | **Étant donné** N = 4 et t = 15 min, **quand** on calcule le plafond, **alors** il vaut 60 (et non 67), et le nombre d'ennemis vivants ne dépasse jamais 60 pendant 10 vagues simulées | Logique |
| CA-02 | F2, V4 | **Étant donné** un Faucheur apparu à la vague 10 avec N = 4 et `h = 0,2`, **quand** il apparaît, **alors** il a 311,616 PV (±0,01) ; avec N = 1, 194,76 | Logique |
| CA-03 | F4, V5 | **Étant donné** 10 000 Élites à N = 4, **quand** on compte les seconds affixes, **alors** 50 % ± 1,5 %, jamais deux fois le même affixe sur un Élite ; à N = 2, 0 | Logique |
| CA-04 | F5, F6 | **Étant donné** N = 2 et les données (`k` = `s` = 1,0 en v116), **quand** le boss de 10:00 apparaît, **alors** 2 fois les PV du créneau (23 000) et un seuil de déséquilibre de 200 | Logique |
| CA-05 | B4, F8 | **Étant donné** N = 3 et un Mortier de phase 2, **quand** il est lancé, **alors** 5 cercles sont annoncés sous chacun des 3 héros vivants, chacun avec un télégraphe ≥ 0,5 s ; à N = 1, 8 cercles sous le héros | Intégration — **non retenu** (ancienne B4, remplacée par le ciblage à la menace le 2026-11-22) |
| CA-06 | B5 | **Étant donné** 2 héros dans le cercle du Lingot partagé au boss de 10:00 (×1,0), **quand** il tombe après un préavis d'au moins 2,0 s, **alors** chacun subit 45 dégâts de feu (armure ignorée, résistance au feu appliquée) ; seul dans le cercle, `min(90 ; 0,6 × PV max)` ; aucune attaque de groupe à N = 1 | Intégration |
| CA-07 | B7, B10, F13 | **Étant donné** le modèle d'équilibrage mis à jour (Failles, Autels et forge inclus, build moyen réel), **quand** on simule les boss à N = 1 et N = 2 à 4 **pour chacun des quatre héros**, **alors** chaque durée solo est dans la cible du GDD Boss F1, et durée(N) / durée(N = 1) ∈ [0,78 ; 1,05] (révisé le 2026-12-04) | Équilibrage (`boss_ttk_test.gd` étendu) |
| CA-16 | B10 | **Étant donné** 40 graines et le build moyen réel à 20 min, **quand** on calcule le DPS de chaque héros, **alors** chacun est entre 0,85 et 1,15 fois la moyenne des quatre | Équilibrage |
| CA-08 | P1, P3 | **Étant donné** 3 héros dont un mort, **quand** un allié ramasse une gemme de valeur 10, **alors** le ramasseur et l'allié vivant à 10 m reçoivent 10, le mort 5, et un allié vivant à 20 m 0 | Logique |
| CA-09 | P7, F9 | **Étant donné** 1 000 graines de 100 Faucheurs de la vague 10, **quand** ils meurent à N = 2, 3 et 4, **alors** l'or moyen par joueur vaut 1,0 ± 0,05 fois `200 / M(N)` à chaque N, et la ferrite moyenne par joueur vaut `4,2 / M(N)` ± 0,1 (1,5 ± 0,1 à N = 4) ; même graine, mêmes gains | Logique |
| CA-10 | M3, F10 | **Étant donné** un allié qui reste 3 s près d'une stèle sans être touché, **quand** les 3 s finissent, **alors** le mort revient à 50 % de ses PV max, invulnérable 2 s. **Étant donné** un coup reçu à 2 s, **alors** le retour a lieu à 3,5 s. **Étant donné** une sortie du rayon à 2 s, **alors** le compteur repart de 0. Deux sauveteurs : toujours 3 s | Intégration |
| CA-11 | M2 | **Étant donné** tous les héros morts, avec des délais en cours et une réanimation à 2,9 s, **quand** le tick se termine, **alors** défaite. **Étant donné** un héros qui réapparaît à ce tick, **alors** pas de défaite | Intégration |
| CA-17 | M0, M1 | **Étant donné** 3 héros en coop qui meurent à 1 s d'écart à 15 min, **quand** on avance la simulation, **alors** chacun revient 12,5 s après sa propre mort, sans limite de vies (Normal) | Intégration |
| CA-18 | Règle commune 7 | **Étant donné** un Faucheur de la vague 10 en Difficile à N = 4, **quand** il apparaît, **alors** 30 × 6,492 × 1,15 × 1,6 = 358,3584 PV (±0,01), et le plafond d'ennemis à 10 min vaut 60 | Logique |
| CA-19 | Règle commune 8, F14 | **Étant donné** une coop à 2 dont le joueur 2 a sa forge ouverte, **quand** la pause atteint 13 s, **alors** la vague suivante n'est pas partie, le HUD dit « on attend J2 », chaque tick au-delà de 6 s sort de l'horloge de rythme ; à 45 s elle part même forge ouverte ; un joueur à terre ou coupé ne retient rien ; en solo la pause reste de 6 s | Intégration |
| CA-20 | Règle commune 9 | **Étant donné** une partie en ligne à 2 perdue, **quand** chacun appuie sur « Rejouer ensemble », **alors** tous deux sont au salon sans nouvelle connexion, chacun avec son héros, personne prêt ; quand l'invité se met prêt et que l'hôte lance, une seconde partie démarre et les commandes de l'invité arrivent à l'hôte | Intégration + harnais réseau |
| CA-12 | F12 | **Étant donné** un héros avec +2,0 de dégâts en couche `add` et `K = 3`, **quand** on lit `damage_mult`, **alors** 2,2 (et non 3,0) ; avec −0,48 et −0,62 de recharge en hâte, la recharge vaut 0,476 × la base | Logique |
| CA-13 | Objets R9 | **Étant donné** une partie avec `max_per_match = 1`, **quand** un Unique a été pris, **alors** aucune offre suivante ne propose d'Unique | Logique |
| CA-14 | L4, L5 | **Étant donné** 4 héros et 40 ennemis, **quand** on capture l'écran depuis la caméra de jeu, **alors** tous les télégraphes ennemis sont visibles, aucun effet allié n'utilise une forme pleine au sol ni une couleur réservée, et chaque héros a un contour de sa couleur de joueur | Capture `production/qa/evidence/coop-lisibilite-*.png` + avis de Juan David |
| CA-15 | ADR-0012 | **Étant donné** la scène à 60 ennemis avec 4 héros (3 simulés par IA), **quand** on la mesure pendant une vague où 60 ennemis meurent en 20 s, **alors** image moyenne ≤ 16,6 ms et pire image ≤ 20 ms sur le PC cible ; trafic ≤ 40 ko/s par client, lots de butin au sol (4 par ennemi tué) compris ; jamais plus de `pickup.max_on_ground` lots par joueur | Performance (`/perf-profile`) |

**Tests (2026-11-22)** : CA-02, CA-03, CA-18 → `tests/unit/waves/wave_coop_scaling_test.gd` et
`tests/integration/coop/coop_wave_scaling_test.gd` ; CA-04 → `tests/unit/bosses/boss_schedule_test.gd`,
`boss_stagger_test.gd`, `tests/balance/boss_ttk_test.gd` ; CA-07 (solo, chaque héros ; coop N = 2 à 4, ×1,01, et ×1,01 à ×1,03 quand le plus gros DPS est visé) → `boss_ttk_test.gd` ;
B4 (ciblage à la menace) → `tests/unit/enemies/target_threat_damage_test.gd`, `tests/integration/bosses/boss_threat_targeting_test.gd` ; CA-09 → `tests/unit/economy/drop_tables_coop_test.gd` ; CA-12 →
`tests/unit/stats/stat_block_soft_cap_test.gd` ; CA-13 → `tests/unit/progression/item_unique_limit_test.gd` ; CA-16 →
`tests/balance/power_curve_test.gd`. Plafonds d'empilement → `tests/unit/items/stack_caps_test.gd` ; S1 →
`tests/unit/enemies/target_guard_taunt_test.gd` ; couleur du Bourreau → `tests/unit/items/transformation_colors_test.gd`.
CA-14 (contours seulement) → `tests/unit/ui/player_outline_test.gd`, `tests/integration/coop/coop_allies_hud_test.gd`,
capture `production/qa/evidence/coop-contours-2026-11-22.png` (avis de Juan David à donner). Retour après un
redémarrage, mutateurs et marques chez l'invité → `tests/integration/net/net_guest_sync_test.gd`,
`tests/unit/net/rejoin_ticket_test.gd`, `tests/unit/net/mark_mirror_test.gd`. CA-19 → `tests/integration/coop/coop_break_test.gd`,
`tests/unit/ui/combat_hud_model_test.gd` (texte), `tests/integration/net/net_replication_test.gd` (invité) ; CA-20 →
`tests/integration/net/net_replication_test.gd`, `tests/integration/menus/net_lobby_menu_test.gd` et le harnais à deux
processus `tools/net/run_two.sh replay 15`.

Les critères **AM-01 à AM-12** de la section « Améliorations (augments) en multijoueur » font partie de ce GDD au même
titre que CA-01 à CA-20.

## Recommandations classées (la plus utile d'abord)

1. **Mettre à jour le modèle d'équilibrage avant de toucher aux chiffres** (solo et coop). `tests/balance/boss_ttk_test.gd`
   ignore les Failles, les Autels, la forge et les Uniques multiples : il valide un build 3 à 5 fois plus faible que la
   partie réelle (A1, A4). Ajouter ces sources au modèle, plus un build « optimisé » plafonné. *Aucun changement de
   données.* **Code (2026-11-22)** : `tests/balance/balance_model.gd` (vrai code des offres, stats, Failles, Autels, forge),
   `power_curve_test.gd`, `boss_ttk_test.gd` par héros (A6).
2. **Forge par joueur** en coop (règle commune 6) : sans elle, chaque héros perd 12 à 30 % de DPS et l'or ne sert
   qu'au Marchand. Données : `forge.json > per_slot: true` (nouvelle clé, lue par `MatchServer.can_use_forge` et
   `forge_hero`).
3. **Limiter les Uniques à 1 par partie**, comme le dit déjà le GDD Objets (R9) : −13 à −25 % sur l'optimisé. Données :
   `loot_items.json > unique_generator.max_per_match: 1` (nouvelle clé, lue par `ItemDB.roll_choices`). Utile en solo.
   **Code (2026-11-22)** : limite atteinte → la rareté « unique » n'a plus d'objet (mêmes flux), offre complétée par
   `fallback_item` si besoin.
4. **Rendements décroissants et hâte** (F12) : c'est le frein principal, −40 à −48 % sur l'optimisé. Données :
   `stats.json > damage_mult.soft_cap: 3`, `attack_speed_mult.soft_cap: 1.5`, `skill_damage_mult.soft_cap: 3`,
   `skill_cooldown_mult.kind: "haste"` (même chose pour `dash_cooldown_mult` et `attack_cooldown_mult`). Nouvelles
   clés, à lire dans `stat_block.gd`. Utile en solo. **Code (2026-11-22)**, fiche et cartes en valeur réelle (F12).
5. **Moins d'offres hors niveau** : `arena_waves.json > rift.reward_min_rarity: "rare"` (au lieu de `"epique"`), ou
   `rift.max_per_match: 3` (au lieu de 5). Utile en solo. **Code (2026-11-22)** : « rare ou mieux » retenu (−15 à −20 %
   sur le moyen réel à 20 min) plutôt que 3 Failles au plus (−5 % à 20 min seulement, et plus aucune Faille après la
   vague 10) : le nombre de Failles, donc la variété de la seconde moitié, est gardé.
6. **Plafonner les effets empilables** : `max_stacks: 2` pour `finisher_explosif`, `gant_surcharge` et
   `vampirisme_rouille` dans `loot_items.json` ; `stats.json > crescent_count_add.max: 6`, `shard_count_add.max: 10`,
   `ember_count_add.max: 4`. Petit gain en DPS, gros gain en lisibilité à plusieurs. **Code (2026-11-22)** ; voie de forge
   « croissant » ramenée de 7 à 6 rangs pour ne jamais vendre un rang sans effet.
7. **Parité des héros à 20 min** (B10, CA-16) avant tout réglage des boss : le lot A fait passer le
   rapport Demain-9 / Fantassin de 1,88 à 2,31. Leviers : `combo_damage` et `skill` de Demain-9 et Sévère, affinités
   `hero_affinity`. **Code (2026-11-22)** : affinités, arrachement de rouille et flammèches seulement (leviers sans effet au
   niveau 1, R7 intact) ; Demain-9 tirait sa fin de partie de ses critiques (×1,48 contre ×1,10 au Fantassin).
8. **Boss en coop** : `bosses.json > coop.health_per_extra_hero: 1.0` (au lieu de 0,75) et
   `coop.stagger_per_extra_hero: 1.0` (au lieu de 0,5), plus les règles B4 à B6. **Code (2026-11-22)** : `k` = `s` = 1,35 (données v28) ; B4 devenu le **ciblage à la menace**
   (décision de Juan David, données v35, sans toucher `src/gameplay/bosses/`) ; B5 et B6 non retenus pour l'instant.
   Durée coop ×1,01 à ×1,03 le solo (A6).
9. **Vagues en coop** : `arena_waves.json > coop_health_per_player: 0.2` et `coop_second_affix_per_player: 0.25`
   (nouvelles clés, lues par `WaveComposer.health_multiplier` et `insert_elites`) ; `coop_scale_per_player` reste à 0,6.
   **Code (2026-11-22)**.
10. **Économie en coop** : diviser l'or et les probabilités de matériaux par `M(N)`, avec l'arrondi aléatoire de F9. Données :
   `currencies.json > coop_divide_by_scale: true` (nouvelle clé, lue par `MatchServer.roll_drops`). **Code (2026-11-22)**.
11. **Réapparition coop, puis réanimation** (M0 à M7) : coder d'abord F3 et un délai par héros, puis le nouveau bloc
    `arena_waves.json > revive`. Changement le plus visible pour le joueur.
12. **Lisibilité** : couleur de joueur (L5) ; `loot_items.json > transformations.families.puissance.color` hors du rouge,
    et toutes les auras de transformation à la couleur du joueur ; formes au sol des alliés en anneaux (L4).
    **Code (2026-11-22) pour la couleur du Bourreau seulement** (argent acier `#d9e2ec`) ; le reste à faire.
13. **Rôles** : provocation de la garde de Brèche (`enemies.json > ai.targeting.guard_threat_bonus: 12`), puis les
    synergies S2 à S5 ; héros Soutien plus tard. **Code (2026-11-22) pour S1** ; S2 à S5 à faire.

Après 3 à 6, refaire tourner le modèle mis à jour (point 1). Les PV des boss (`mid_boss_health`, `grand_recycleur.health`)
et la montée de fin de partie (`health_growth_late`) seront probablement à baisser un peu, pas à monter. Hors périmètre
assumé : le tempo (A2, point 6). **Résultat (2026-11-22)** : avec la cible fixée sur le build moyen réel (et non plus le
build du test), les PV des boss ont dû **monter** (+47 %, +39 %, +57 %) ; `health_growth_late` est resté à 0,02 (le
nettoyage des vagues reste dans 15 – 60 %).

## Open Questions

**Q1. Comment freiner les pics de puissance, en solo comme en coop ?**

- A. **Lot A** : rendements décroissants, hâte, effets ≤ 2, 1 Unique par partie (recommandé : c'est le seul qui réduit
  l'écart entre parties chanceuses et normales).
- B. Seulement monter PV et dégâts des ennemis : simple, mais les builds moyens deviennent trop faibles et l'écart
  demeure.
- C. Garder la puissance, qui fait partie du fantasme, et la canaliser dans le mode Survie ; corriger seulement les
  Uniques.
- D. Ne rien changer en solo, appliquer les freins seulement en coop (deux jeux à équilibrer).

**Q2. Mise à l'échelle des vagues en coop ?**

- A. `M(N)` inchangé, PV +20 % par joueur, second affixe à partir de 3 joueurs (recommandé : charge par joueur 1,0 à
  1,1, gratuit en performances).
- B. `M(N)` plus fort (0,8) : plus d'ennemis, mais le plafond de 60 est atteint vers 10 min à 4.
- C. Seulement des PV (+30 % par joueur).
- D. Garder l'actuel (coop plus facile que le solo).

**Q3. Boss en coop ?**

- A. `k = 1,0`, déséquilibre `s = 1,0`, attaques sur chaque héros et une attaque de groupe par boss (recommandé).
- B. `k = 1,33` sans nouvelles attaques (même durée, mais quatre joueurs qui tapent sans se soucier les uns des autres).
- C. Garder `k = 0,75` : combats 35 % plus courts en coop.
- D. PV qui s'adaptent au DPS mesuré du groupe (contraire au Pilier 4, car on punit le bon build).

**Q4. Mort en coop ?**

- A. Délai du GDD (`5 + 0,5 t`, à coder), plus réanimation par un allié en 3 s (recommandé).
- B. Délai du GDD seul.
- C. Réanimation seulement : un mort attend qu'on le relève ou la fin de la vague.
- D. Vies partagées par l'équipe : c'est ce que fait le code aujourd'hui (2 vies, 3 s, comme en solo).

**Q5. Rôles et Soutien ?**

- A. Synergies dans les kits existants (S1 à S5) et effets d'allié par les augments ; héros Soutien après l'Alpha coop
  (recommandé).
- B. Créer un 5e héros Soutien avant de lancer la coop.
- C. Pas de Soutien : la coop reste quatre DPS, et la difficulté se règle uniquement par les chiffres.

**Q6. Quel mode après l'arène coop ?**

- A. Défi à graine de la semaine (recommandé : faible coût, forte rejouabilité).
- B. Raid de boss.
- C. Survie en horde.
- D. Objectifs partagés (escorte, défense, capture).

**Q7 à Q9** : voir « Questions pour Juan David » dans la section « Améliorations (augments) en multijoueur » (touche
d'ouverture de la réserve, offres en solo, délai de réapparition pendant le choix).

## Historique des réglages de `net.json` (2026-12-10, audit AAA constat 25)

Les champs `_doc` / `_<clé>` de `assets/data/net.json` ne gardent qu'une ligne par réglage (ce que c'est, l'unité, le sens). Le texte long d'avant, qui mêlait explication et historique des audits, est conservé ici tel quel, à raison d'une entrée par champ (chemin dans le JSON, puis l'ancien texte). Aucune valeur de réglage n'a changé.

- **`_doc`** : Réglages réseau (ADR-0015 « Précisions », ADR-0016 points 3, 6, 11 ; plan multijoueur E08). Aucune valeur réseau en dur dans le code : port, délais, plafonds et fréquences sont lus ici (GameData > net). Durées en secondes (_s) ou millisecondes (_ms), comme dans le nom.
- **`_auth_timeout_s`** : Délai pour qu'un invité se présente (« bonjour » versionné) avant d'être coupé (SceneMultiplayer.auth_timeout, ADR-0016 point 3). auth_messages_max : messages d'authentification au plus d'un pair non authentifié, au-delà il est coupé tout de suite. spare_connections : connexions ENet de réserve au-delà de max_players − 1, pour que des pairs muets en cours d'authentification ne bloquent pas le salon (le nombre de joueurs reste max_players).
- **`_ready_timeout_s`** : Démarrage synchronisé : un invité MUET (ni « prêt » ni signe de vie) pendant ce délai est renvoyé au menu ; la partie démarre sans lui. Les signes de vie d'un invité qui charge ne repoussent jamais le départ au-delà de 2 × ce délai. 45 s : un PC lent peut se figer longtemps à sa première image (vu : 22 s en rendu logiciel le 2026-11-22).
- **`_rejoin_ticket_period_s`** : Côté invité (2026-11-22) : en partie, le billet de retour (user://net/rejoin.json : adresse, emplacement, secret, dernier signe de vie) est réécrit toutes les rejoin_ticket_period_s secondes. Relancé après un plantage, le jeu reprend sa place si le billet date de moins de reconnect_grace_s + timeout_max_ms + cette période (l'hôte reste juge, src/net/rejoin_ticket.gd > window_s).
- **`_upnp`** : Hôte (E28) : ouverture automatique du port sur la box par UPnP, dans un fil. upnp_discover_ms : durée de la recherche de la box (UPNP.discover, bloquante). upnp_lease_s : durée de la redirection (finie : un plantage ne la laisse pas ouverte), supprimée en quittant le salon, dans un fil (audit point 72 : la box met 1 à 3 s, le jeu gelait). upnp_stop_wait_ms : attente au plus, en fermant le jeu, de cette suppression (au-delà, abandon : la redirection expire seule). Jamais pour un bot ni un test.
- **`_timeout`** : ENetPacketPeer.set_timeout(timeout_limit, timeout_min_ms, timeout_max_ms), appliqué des deux côtés à chaque connexion (défauts ENet : 32 / 5 000 / 30 000 ms). 15 s au plus : un PC lent figé plus de 8 s au premier affichage d'un ennemi était coupé (vu le 2026-11-22 en rendu logiciel) ; l'invité précharge aussi les scènes répliquées pendant son chargement.
- **`_enet_throttle`** : ENetPacketPeer.throttle_configure(intervalle, accélération, décélération), appliqué à chaque connexion. Décélération 0 : ENet ne jette jamais nos paquets non fiables (entrées, instantanés) après un pic de ping ; par défaut il en jetait jusqu'aux trois quarts pendant plusieurs secondes au début d'une partie (harnais, 2026-11-22).
- **`_loading_timeout_ms`** : Pendant le démarrage synchronisé (réglages envoyés → « go »), un PC peut se figer plusieurs secondes (chargement de l'arène, compilation des shaders) : le délai de coupure ENet passe à cette valeur (minimum et maximum), puis revient à timeout_min_ms / timeout_max_ms au départ de la partie.
- **`_snapshot_fallback`** : Repli automatique (ADR-0016 point 11) : le débit montant réel de l'hôte ne se mesure pas ; la saturation se voit à la perte ou au ping d'un invité. Pire perte ≥ snapshot_fallback_loss (part) ou pire ping ≥ snapshot_fallback_rtt_ms pendant snapshot_fallback_after_s secondes de suite : passage à snapshot_hz_fallback ; retour à snapshot_hz après snapshot_fallback_hold_s secondes saines.
- **`_hits_per_batch_max`** : Audit point 50 : chiffres de dégâts (coups) au plus par lot d'événements de l'hôte, tous frappeurs confondus. Partagés à parts égales entre les frappeurs du lot (chaque héros, et les ennemis et pièges) ; la part inutilisée de l'un revient aux autres. Au-delà : chiffres perdus (compteur dropped_hits), jamais l'état. 48 coups × 12 octets = 576 octets par lot au plus.
- **`_hash_resync`** : Audit point 51 : l'invité compare chaque seconde l'empreinte des PV des ennemis à celle de l'hôte. Après hash_resync_after empreintes différentes de suite (3 s), il demande une image complète des entités (celle de la reconnexion) ; ses répliques sont reconstruites et leurs PV recalés au prochain instantané. L'hôte en accorde au plus une toutes les image_request_cooldown_s secondes par invité (une image pèse quelques ko sur le canal fiable).
- **`_input`** : Canal des entrées (non fiable ordonné, canal 2) : les N dernières trames par paquet (redondance contre la perte : 9 couvrent une rafale de 8 paquets perdus de suite, trames de 6 octets, 59 octets par paquet) ; au-delà de input_packets_per_s_max paquets par seconde, un invité est limité (paquets ignorés et comptés). reliable_rpcs_per_s_max : même limite pour ses demandes fiables.
- **`_input_budget`** : Audit point 11 : l'hôte borne les PAS joués par le héros d'un invité, pas seulement ses paquets. input_step_budget_margin : pas de rattrapage d'avance au plus ; un tick où le héros prédit attend sans trame en rend un, chaque pas de rattrapage (deux trames au même tick) en coûte un, donc au plus N + marge pas sur toute fenêtre de N ticks de l'hôte (×1 en continu au lieu de ×2 pour un client modifié). 20 = prediction_jitter_buffer_ticks : un tampon plein se rattrape après les attentes (au plus prediction_hold_max_ticks par gel) ; au-delà, le surplus attend ou est fusionné et l'horloge de l'invité ralentit (prediction_dilation_gain). input_max_lead_ticks : avance au plus d'une trame sur le tick de l'hôte (écart de référence pris à la première trame) ; 45 ticks (750 ms) couvrent les 9 trames d'un paquet, une gigue de 250 ms et la dilatation d'horloge ; au-delà, la trame est rejetée, sauf si l'avance dure 45 ticks de suite (hôte figé) : la référence est reprise.
- **`_replica`** : Invité (plan multijoueur E13b) : une réplique est placée à sa position interpolée (interp_delay_ms en arrière de l'hôte) ; si elle saute de plus de replica_snap_m mètres d'un tick à l'autre (téléportation, réapparition), elle y est posée sans vitesse (pas de course d'animation).
- **`_prediction`** : Prédiction du héros local de l'invité (ADR-0015 point 6, plan multijoueur E19, essai E18a). prediction_heroes : héros dont le kit est prêt (les autres restent placés par l'hôte, comme en J1) ; leurs compétence et ultime partent aussi tout de suite chez l'invité (effets décidés par l'hôte), sa jauge d'hôte n'étant pas reprise pendant prediction_ult_grace_ticks après un ultime lancé ici. Contact d'un geste avec une réplique d'ennemi (piqué, percée) : rayon du geste + prediction_contact_margin_m, la réplique prolongée de sa vitesse × prediction_contact_lookahead_s (son retard d'affichage + l'avance de l'invité). Écart à l'accusé de l'hôte sous prediction_deadzone_m : rien n'est rejoué. Correction rejouée sous prediction_smooth_max_m : gommée à l'image (part gardée par tick : prediction_smooth_keep) ; au-delà, le héros est posé tel quel, sauf pendant un recul reçu chez l'hôte (arrivé un aller-retour plus tard) : gommé jusqu'à prediction_knockback_smooth_max_m. prediction_buffer_target : trames de l'invité qui attendent chez l'hôte après son tick (visée de l'horloge) ; prediction_dilation_gain : % d'accélération par trame d'écart, borné par time_dilation_max. Chez l'hôte, le tampon d'un invité prédit garde jusqu'à prediction_jitter_buffer_ticks trames avant d'en fusionner ; sans trame à un tick, son héros attend (au plus prediction_hold_max_ticks ticks de suite) au lieu de répéter sa dernière trame, pour suivre exactement la trajectoire prédite ; au-delà de prediction_catchup_above trames en attente (rafale rattrapée), il en joue deux par tick.
