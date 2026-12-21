---
status: draft
source: assets/data/heroes/*.json, stats.json, loot_items.json, progression.json, enemies.json ; src/gameplay/ (lecture seule) ; GDD game-concept, multijoueur-pve, gestion-de-partie, combat-et-degats, heros-et-competences, stats-et-modificateurs, xp-et-niveaux, ia-ennemie, arene-procedurale, mutateurs-de-partie, objets-et-raretes, systems-index ; design/multijoueur/technique.md, etat-des-lieux.md
date: 2026-11-21
verified-by: —
---

# Multijoueur PVP (équipes, 2v2 d'abord)

> **Status**: In Design — conception de nuit du 2026-11-21, à valider par Juan David
> **Author**: Claude (rôles : game-designer, systems-designer)
> **Palier**: Alpha (après la coop : ordre validé dans Game Concept, « solo/PVE d'abord, coop ensuite, PVP en dernier »)
> **Last Updated**: 2026-11-21
> **Implements Pillar**: Pilier 4 — Le skill décide, pas le temps de jeu ; Pilier 1 — Facile à prendre en main,
> difficile à maîtriser ; Pilier 2 — Le hasard au service du joueur. Anti-pilier respecté : « pas de sabotage de sa
> propre équipe : le trolling vise l'adversaire » (Game Concept).
> **Systèmes couverts** : 23 Objectifs PVP (règles du mode), une partie de 30 Emotes & trolling (actions de troll qui
> ont un effet de jeu), et les règles d'équité dont 32 Sessions & classement aura besoin.

**En bref (pour débutant)** :
1. Mode conseillé pour jouer à 2 contre 2 entre amis : **Débordement**. Chaque équipe affronte les monstres dans sa moitié d'arène et envoie des « cadeaux » (monstres, malédictions) à l'autre équipe.
2. Si trop de monstres restent en vie dans ta moitié, ton **Fanal** (ton objectif) faiblit. Toutes les 3 minutes, des **Brèches** s'ouvrent pour aller frapper l'autre équipe.
3. Les héros ont été faits contre des monstres : entre héros, on meurt trop vite en fin de partie, on peut rester presque toujours invulnérable en dashant, et certaines projections envoient à 15 m.
4. Le document propose des règles PVP rangées dans un fichier de données à part (`pvp.json`) : un duel dure alors 1,5 à 4 s, et au moins 1,2 s à deux contre un.
5. Six questions attendent Juan David à la fin (mode, rythme du combat, objets, trolling, couleurs, dash).

**Légende utilisée partout** : **(code)** = ce que fait le jeu aujourd'hui ; **(GDD)** = règle déjà écrite dans un
autre GDD ; **(proposition)** = nouveauté de ce document, à valider. ⚠ = le code et un GDD ne disent pas la même chose
et l'écart change le résultat.

**Petit lexique** :
- **TTK** (*time to kill*) : temps pour tuer un adversaire. **Coups pour tuer** : nombre de coups qui infligent des dégâts avant la mort.
- **i-frames** (invulnérabilité de récupération) : la courte période après un coup reçu pendant laquelle le héros ne peut plus être blessé.
- **Contrôle** : tout ce qui retire la maîtrise de son héros (étourdissement, projection, annulation d'attaque).
- **Ténacité** (proposition) : réduction des contrôles quand on en subit plusieurs de suite.
- **Moitié** : chaque équipe joue dans sa moitié d'arène (mode Débordement).
- **Rancune** (proposition) : ressource d'équipe gagnée en tuant des monstres, dépensée pour « troller » l'équipe adverse.
- **Fanal** : objectif à protéger de chaque équipe, une tour-lanterne gothique dont la flamme descend avec ses PV (nom et look choisis par Juan David le 2026-12-17 ; il s'appelait la « Foreuse », d'après la « foreuse de Vulcain » du GDD coop). Clés de données `fanal*` depuis le 2026-12-17 (data_version 270).
- **Build PVP-niveaux / moyen réel / optimisé** : trois façons de construire son héros, reprises du modèle de
  `multijoueur-pve.md` (A1). *PVP-niveaux* = seulement les offres de niveau (le cas le plus proche d'une partie PVP sans
  Failles ni Autels).

## Overview

Le PVP de Best Slayer oppose deux équipes de héros (2v2 d'abord, 3v3 et 5v5 ensuite) dans une arène en miroir. Ce
document compare quatre modes et recommande, pour commencer entre amis, le mode **Débordement** : chaque équipe se bat
contre les vagues PVE dans sa moitié d'arène, gagne de la **Rancune** en tuant vite, et la dépense pour envoyer des
ennemis et des malédictions chez l'adversaire. Quand une moitié déborde (trop d'ennemis vivants), le Fanal de cette
équipe perd des PV. Des **Brèches** s'ouvrent à heures fixes et permettent d'envahir l'autre moitié pour frapper ses
héros ou son Fanal. Le document chiffre ensuite ce qui casse quand des héros conçus contre des monstres se battent
entre eux (temps pour tuer, invulnérabilités, projections, soins, Uniques) et propose une **couche de règles PVP**
dans les données (`assets/data/pvp.json`, nouveau fichier), sans dupliquer l'équilibrage PVE.

## Player Fantasy

**« On a été plus forts qu'eux, et on leur a fait savoir. »** Le joueur veut deux choses à la fois. D'abord le
plaisir du rogue-like : un build qui grandit, des combos qui nettoient une vague. Ensuite la domination (profil
**Killers**, Game Concept) : voir l'autre équipe crouler sous la meute qu'on vient de lui envoyer, revenir par la
Brèche et finir leur Fantassin d'un Pétard renvoyé. Les **Achievers** y trouvent la maîtrise : nettoyer plus vite que
l'adversaire, savoir quand dépenser sa Rancune et quand envahir.

Le trolling est **dirigé** : il fait rire celui qui le lance et râler celui qui le reçoit, mais il ne touche jamais un
allié. Une défaite doit se lire (« ils ont nettoyé plus vite », « on a ouvert la Brèche trop tard »), jamais se subir
(« je suis mort sans rien voir », « il était invulnérable tout le combat »).

## Analyse

### A0. Ce qui existe déjà pour le PVP

| Élément | État | Où |
|---|---|---|
| Équipes dans les dégâts | **(code)** Un paquet de dégâts porte une équipe (`team`) et `Combat.apply` ignore une cible de la même équipe (pas de tir ami), sauf `friendly_fire`. Mais il n'existe que deux équipes écrites en dur : `"hero"` et `"enemy"`. Tous les héros sont `"hero"`, donc deux héros ne peuvent pas se blesser aujourd'hui. | `combat.gd` l. 34, `player.gd` l. 1140 et 1323, `match_server.gd` l. 139 |
| Délai de réapparition PVP | **(code)** `MatchMath.pvp_respawn_seconds(L, t)` = GDD Gestion F4. La fonction existe mais **n'est appelée nulle part**. | `match_math.gd` l. 50 |
| Crédit du Pétard repoussé | **(code)** L'explosion est créditée au héros qui a tué le Pétard pendant sa mèche, sinon à celui qui l'a repoussé dans les 2 s (`credit_window`). Elle blesse aujourd'hui les héros (équipe `"enemy"`). | `enemy_rules.gd` `blast_credit`, `petard.gd` |
| Mode PVP dans les données | **(code)** Aucun : ni mode dans `arena_waves.json`, ni clé `pvp` dans `assets/data/`. | — |
| Règles PVP écrites | **(GDD)** Mode 2v2 à 5v5 avec objectifs ennemis à détruire (Gestion R2) ; réapparition `T_pvp` et mort subite à 40 min (Gestion F4) ; pas de tir ami (Combat R9) ; résistances des héros ±0,50 (Combat F2) ; compensation de latence 150 ms (Combat F10) ; gemme d'élimination ×0,35 (XP) ; chaque héros une fois par équipe, jauge d'ultime remplie sur les adversaires, marques visibles (Héros) ; arène en miroir (Arène R5) ; mêmes mutateurs pour les deux équipes (Mutateurs, question ouverte) ; pas d'invulnérabilité pendant le choix d'une offre (Objets). | voir `etat-des-lieux.md` §2 |

**Comportements du code qui deviennent des règles PVP dès que deux héros peuvent se toucher** (lus dans `player.gd`) :

1. **Un coup qui inflige des dégâts** (non « doux ») étourdit 15 ticks (0,25 s), repousse, **annule l'attaque en cours**
   de la victime et la rend **invulnérable 36 ticks (0,6 s) contre tout le monde**. Les dégâts « doux » (zones au sol)
   ne donnent pas d'invulnérabilité.
2. **Le dash rend invulnérable** pendant toute sa durée (6 à 10 ticks selon le héros), **l'attaque en dash aussi**
   (`_special_kind == "dash"`), et **toute la préparation d'un ultime** (`_ult_windup_left >= 0`).
3. **La recharge du dash démarre au début du dash.** Un nouveau dash ne peut partir qu'une fois le précédent fini
   (`_start_dash` n'est appelé que hors `is_dashing`, et `hero_dash.gd > can_start` refuse pendant un dash). Le plancher
   de recharge est ×0,3 (`hero_controller.json`). Si la recharge est plus courte que le dash, le héros enchaîne donc ses
   dashs avec **un seul tick** vulnérable entre deux.
4. **L'armure ne réduit que les dégâts physiques** (Combat F1 étape 4). Sévère frappe tout en feu, les compétences de
   Brèche et de Demain-9 sont en Faille.

### A1. Temps pour tuer un héros de même niveau

Modèle : celui de `multijoueur-pve.md` (A1), même script, mêmes 40 graines, même calendrier de niveaux (niveau 7 à
5 min, 14 à 15 min, 21 à 25 min). DPS sur cible unique ; on compte que l'attaquant frappe 60 % du temps (même valeur
que pour les boss). « Coup moyen » = moyenne des trois coups du combo, critique moyen et Finisher explosif compris.

**Ce que pèsent les héros** (build PVP-niveaux, puis optimisé) :

| Héros | PV / armure niv. 1 | PV / armure 5 min | 15 min | 25 min | Coup moyen 5 / 15 / 25 min | DPS 5 / 15 / 25 min |
|---|---|---|---|---|---|---|
| Fantassin | 100 / 10 | 128 / 21 | 185 / 41 | 226 / 57 | 26 / 48 / 68 | 118 / 351 / 786 |
| Brèche | 165 / 32 | 204 / 77 | 265 / 124 | 326 / 143 | 37 / 75 / 126 | 129 / 373 / 844 |
| Sévère | 83 / 0 | 110 / 4 | 149 / 11 | 181 / 17 | 30 / 48 / 73 | 168 / 516 / 1 470 |
| Demain-9 | 76 / 0 | 94 / 5 | 120 / 8 | 164 / 13 | 34 / 69 / 100 | 211 / 715 / 1 607 |
| *Optimisé, 25 min* | | | | Fantassin 511 / 138, Brèche 673 / 150, Sévère 366 / 101, Demain-9 343 / 88 | 196 / 278 / 149 / 260 | 3 683 / 3 917 / 6 580 / 8 769 |

**Le DPS est multiplié par 13 à 21 entre le niveau 1 et 25 min, les PV seulement par 2 à 2,3.** C'est la même cause
que le « très fort très vite » du PVE (7 axes multiplicatifs), mais en PVP la victime grandit aussi lentement que
l'attaquant grandit vite.

**TTK « brut »** (PV effectifs ÷ (DPS × 60 %), armure contre le physique seulement), sans compter les i-frames :

| Attaquant → victime (PVP-niveaux) | Niveau 1 | 5 min | 15 min | 25 min |
|---|---|---|---|---|
| Fantassin → Fantassin | 3,1 s | 2,2 s | 1,2 s | 0,75 s |
| Demain-9 → Demain-9 | 1,7 s | 0,8 s | 0,30 s | 0,18 s |
| Sévère → Demain-9 | 1,6 s | 0,9 s | 0,39 s | 0,19 s |
| Sévère → Brèche | 3,5 s | 2,0 s | 0,85 s | 0,37 s |
| Fantassin → Brèche | 6,2 s | 5,1 s | 2,8 s | 1,7 s |
| *Moyen réel (Failles, forge)* : Sévère → Sévère | — | 0,8 s | 0,19 s | **0,07 s** |
| *Optimisé* : Demain-9 → Sévère | — | 0,9 s | 0,27 s | **0,09 s** |

**Ce qui se passe vraiment avec le code** : les i-frames de 0,6 s empêchent un deuxième coup de compter avant 0,6 s.
Le TTK réel devient donc `(coups pour tuer − 1) × 0,6 s` :

| Coups pour tuer → temps | Niveau 1 | 5 min | 15 min | 25 min |
|---|---|---|---|---|
| PVP-niveaux, combats entre héros fragiles (Fantassin, Sévère, Demain-9) | 4 – 7 coups, 1,8 – 3,6 s | 3 – 7, 1,2 – 3,6 s | 2 – 6, 0,6 – 3,0 s | 2 – 6, 0,6 – 3,0 s |
| PVP-niveaux, contre Brèche | 9 – 13 coups, 4,8 – 7,2 s | 7 – 15, 3,6 – 8,4 s | 6 – 13, 3,0 – 7,2 s | 5 – 12, 2,4 – 6,6 s |
| Moyen réel, fragiles | — | 3 – 5, 1,2 – 2,4 s | 2 – 6, 0,6 – 3,0 s | **2 – 4, 0,6 – 1,8 s** |
| Optimisé, fragiles | — | 4 – 9, 1,8 – 4,8 s | 3 – 9, 1,2 – 4,8 s | 2 – 7, 0,6 – 3,6 s |

**Lecture** :
- Les i-frames sauvent le PVP du « mort en 0,1 s », **par accident** : elles ont été faites contre les monstres.
- Mais elles ont trois effets mauvais en PVP. (1) **Le premier qui touche gagne l'échange** : le coup annule l'attaque
  adverse et étourdit. (2) **Frapper à deux ne tue pas plus vite** : l'invulnérabilité vaut contre tout le monde, donc
  le 2v1 n'est pas récompensé, ce qui casse l'intérêt du jeu en équipe. (3) **Ce n'est pas le DPS qui compte, c'est la
  taille du coup** : un build de cadence (×1,9 à ×2,9 de vitesse d'attaque) ne sert plus à rien, un gros coup isolé
  (finisher, retour de Lame sur 3 marques) sert énormément.
- À 25 min, **2 coups** suffisent dans près de la moitié des duels moyen réel (7 sur 16) (Sévère et Demain-9 entre elles, Brèche contre
  les fragiles). Un adversaire qu'on ne voit pas venir meurt en 0,6 s : trop court pour réagir (≈ 0,25 s de réflexe
  humain + 0,1 à 0,15 s de latence).
- **Brèche contre Fantassin** dure 2 à 4 fois plus que les autres duels : le Fantassin frappe tout en physique, Brèche a
  32 à 150 d'armure. Contre Sévère (feu), l'armure de Brèche ne sert à rien : Sévère la tue 2 à 4 fois plus vite que
  le Fantassin.

### A2. Ce qui casse, kit par kit

| # | Problème | Chiffres (données ou code) | Règle PVP proposée (détail en Formulas) |
|---|---|---|---|
| K1 | **Dash invulnérable enchaînable** | Part du temps où un héros peut rester invulnérable en enchaînant ses dashs (cycle = max(recharge ; durée du dash + 1 tick)) : Fantassin 21 %, Brèche 10 %, Sévère 19 %, Demain-9 **33 %** au niveau 1. À 25 min en build PVP-niveaux, en moyenne 29 / 14 / 30 / **49 %**, et la pire graine atteint 69 / 27 / 60 / **83 %** (91 % en moyen réel). Au plancher ×0,3 : Fantassin 0,21 s → 9 / 13 = 69 %, Brèche 33 %, Sévère 0,24 s → 9 / 15 = 60 %, Demain-9 0,15 s → 10 / 11 = **91 %** : un seul tick vulnérable sur onze. | **P-Dash** : seuls les 6 premiers ticks du dash sont invulnérables ; recharge ≥ max(0,6 × base ; durée du dash + 0,25 s ; 0,35 s) ; l'attaque en dash n'est plus invulnérable. Part maximale ensuite : 17 à 24 %. Le plancher « durée du dash + 0,25 s » vaut aussi la peine en PVE (Q6). |
| K2 | **Préparation d'ultime invulnérable** | Sévère 1,0 s (`windup`), Brèche 0,48 s, Fantassin 0,3 s + 0,2 s, Demain-9 0,25 s. Les ultimes frappent fort : Brèche 76 et Sévère 82 de base, soit **100 % des PV de Demain-9 au niveau 1**. | **P-Ult** : invulnérabilité de préparation plafonnée à 0,3 s en PVP ; préparation visible par l'adversaire ≥ 0,4 s (même plancher que les télégraphes ennemis, `enemies.json > min_telegraph`) ; ultime soumis au coup amorti. |
| K3 | **Projections énormes** | Le code freine le recul à 30 m/s² pendant les 15 ticks d'étourdissement, puis à 60 m/s² au sol (`player.gd`, `_process_movement`). Distances réelles (simulation au tick, sans compter le petit saut) : ultime de Brèche K = 36 : **14,5 m** sur Demain-9 (kr 0), un quart de l'arène ; Poussée des remparts pleine charge K 32 : 11,8 m ; Couronne de Sévère K 24 : 7,1 m ; finisher de Brèche K 20 : 5,2 m. ⚠ La formule `v² / 60` de Combat F5 surestime ces distances (21,6 m pour K 36) : à corriger dans le GDD Combat. | **P-Recul** : en PVP, `K' = min(0,6 × K ; 17)`, soit 4 m au plus. Assez pour séparer, trop peu pour sortir quelqu'un d'un combat. |
| K4 | **Le coup reçu annule et étourdit, à chaque fois** | 0,25 s d'étourdissement et annulation de l'attaque à chaque coup non doux, quels que soient les dégâts (même un tesson de 8). | **P-Ténacité** : étourdissement réduit de moitié à chaque nouveau contrôle dans les 3 s ; à partir du 3ᵉ, ni étourdissement **ni annulation d'attaque**. Un coup < 5 % des PV max de la victime n'annule jamais son attaque. |
| K5 | **Le 2v1 ne paie pas** (i-frames contre tout le monde) | 0,6 s d'invulnérabilité après n'importe quel coup, monstres compris ; deux attaquants ne tuent pas plus vite qu'un, et un coup de monstre protège un héros des héros adverses. | **P-i-frames** : 30 ticks (0,5 s) d'invulnérabilité **par attaquant héros**, 12 ticks contre tous les héros, et jamais plus de **50 % des PV max perdus en 1 s** face aux héros. Les monstres ont leur propre compteur (36 ticks, contre les monstres seulement). À deux contre un : 1,2 à 2,5 s au lieu de 1,5 à 4 s en duel. |
| K6 | **Coups qui tuent d'un seul coup en fin de partie** | Un lancer de Lame (aller, retour, arrachement de 3 marques), build optimisé à 20 min : 12 × 6,03 (compétence) × 3,72 (dégâts) × 1,5 + 3 × 8 × 6,03 × 3,72 ≈ **940** dégâts, pour 343 à 673 PV à 25 min. Finisher de Demain-9 optimisé : 583. Couronne de Sévère 82 × ×6 de compétence. | **P-Coup amorti** : au-delà de 15 % des PV max de la victime, un coup ne compte qu'à 40 %, plafond 35 %. Il faut au moins 3 coups pour tuer, quel que soit le build. Les builds comptent toujours sous le plafond. |
| K7 | **Armure inutile contre le feu et la Faille** | Sévère → Brèche à 15 min : 6 coups contre 13 pour le Fantassin (A1). Le tank de l'équipe ne tanke que la moitié des héros. ⚠ Constat déjà fait en PVE (`multijoueur-pve.md` A3). | **P-Armure** : en PVP, l'armure réduit aussi les autres types, à moitié : `(A/2) / (A/2 + 100)`. Le plafond de 60 % reste. |
| K8 | **Second souffle (Cape du Dernier Souffle)** | 1 PV au lieu de mourir, 1,5 s d'invulnérabilité, onde de 15 dégâts (recul 16), puis 4 s de riposte qui soigne 60 % des dégâts infligés (jusqu'à 50 % des PV max). **Rechargé après 30 kills de monstres** (`recharge_kills`) : en mode Débordement, on tue 30 monstres en 1 à 2 minutes. C'est une vie en plus à chaque combat. | **P-Souffle** : en PVP, une fois par vie ; rechargé seulement par une élimination de héros (ou 120 s) ; invulnérabilité 0,75 s ; soins de riposte soumis à P-Soins. |
| K9 | **Soins** | Demain-9 (Temps volé) : 12 % des dégâts directs, réserve de 8 PV qui se recharge de 6 PV/s, soit au plus ~6 PV/s durable : **faible**, ne casse rien. Vampirisme Rouillé : 2 PV par kill, sans limite d'exemplaires. Sang Chaud (mutateur) : soin à chaque kill. | **P-Soins** : soins ×0,6 pendant 4 s après un coup reçu d'un héros (« Blessure »). Vampirisme Rouillé limité à 3 exemplaires en PVP. Demain-9 inchangée. |
| K10 | **Garde de Brèche** | Remparts : dégâts ×0,25 pendant 1,35 s toutes les 5 s (27 % du temps), plus Mur d'acier (−60 % de face pendant la charge). Les coups encaissés alimentent son lancer (×2, plafond 32). | **Garder tel quel** : c'est lisible et contournable (passer derrière, attendre la fin). Seule règle : la garde n'empêche pas la Ténacité de compter. À surveiller en essai (« tortue » sur un objectif). |
| K11 | **Marques du Fantassin** | Marques visibles par l'adversaire **(GDD)**. Dégâts d'arrachement 8 par marque × compétence × dégâts (voir K6). | Marques sur un héros : durée 3 s au lieu de 4 ; l'arrachement compte comme un seul coup (soumis au coup amorti). L'éclat de ferraille (3 marques) reste un dégât de zone doux. |
| K12 | **Projectiles sans limite de Sévère** | Croissants, tessons, flammèches sans plafond (décision du créateur du 2026-11-12) ; jusqu'à 99. Avec les i-frames, un seul compte toutes les 0,5 s : la puissance est déjà bornée, mais l'écran est illisible pour la victime. | Plafond **d'affichage et de touches** en PVP : `crescent_count_add` 6, `shard_count_add` 10, `ember_count_add` 4 (valeurs de la recommandation 6 du GDD coop). |
| K13 | **Pétard** | 30 dégâts de feu × l'échelle de vague, rayon 3 m, ne peut pas être interrompu. Aujourd'hui l'explosion blesse les héros des deux camps. Crédit (code) : au héros qui l'a **tué pendant sa mèche**, sinon à celui qui l'a repoussé dans les 2 s. | **Pétard de vague** : explosion créditée → ne blesse que l'équipe adverse du héros crédité (et les monstres) ; non créditée → blesse tout le monde. **Pétard envoyé** (troll) : il porte l'équipe de l'envoyeur (`owner_team`) et ne blesse **que l'équipe visée**, quel que soit le héros qui le tue ou le repousse ; sinon l'équipe visée le « désamorcerait » d'un coup. Voir Trolling. |
| K14 | **Jauge d'ultime** | +1 par tranche de 5 dégâts subis, +0,5 par coup porté, +1 par kill (plafond 100). À 25 min, encaisser 300 dégâts (une vie de Demain-9) donne 60 % de jauge. En Débordement, les coups et les kills sur les monstres remplissent la jauge entre deux Brèches : les 4 héros arrivent ultime prêt à chaque Brèche. | **P-Jauge** : en PVP, +1 par tranche de **5 % des PV max** perdus (20 points pour une vie entière), quel que soit le niveau ; gains sur les monstres (`gain_hit`, `gain_kill`) ×0,5. À la mort, on garde 75 % de la jauge (Héros, question ouverte 3). Cible : **un** ultime par Brèche, pas deux. À mesurer en essai. |
| K15 | **Uniques et offres hors niveau** | Failles et Autels ×3,6 à ×4,1 sur le DPS à 20 min ; 2,6 à 2,9 Uniques par build optimisé ; Unique en couche multiplicative (`primary_share` 0,6) (`multijoueur-pve.md` A2). | Voir « Équilibrage PVE / PVP » : pas de Faille ni d'Autel en PVP, 1 Unique par partie, Unique en couche additive. |

**Ce qui ne casse pas** : les contrôles se limitent à l'étourdissement au coup, au recul et à la garde. Aucun kit n'a
de ralentissement, d'enracinement ou de silence. Les soins de Demain-9 sont faibles. Les télégraphes des héros sont
courts (coups de 3 à 7 ticks de préparation), comme dans un jeu de combat : c'est normal en PVP tant que les
**gros** coups (finisher, ultime) restent lisibles.

**Avec toutes les règles proposées** (P-Armure, P-Coup amorti, P-i-frames avec le plafond de 50 % par seconde ; même
modèle), un duel entre héros fragiles prend **1,5 à 4,0 s** (3 à 9 coups), de 5 min à 25 min, dans les trois builds.
Brèche tombe en 2,5 à 6 s, sauf contre le Fantassin (4 à 8 s : le Fantassin reste son plus mauvais adversaire, ce qui
est un contre lisible) ; Brèche tue un héros fragile en 1,5 à 3 s. À **deux contre un**, la cible tombe en **1,2 à
2,5 s** : le jeu d'équipe paie, sans descendre sous le temps de réaction. Sans le plafond par seconde (12 ticks
globaux seuls ou 6 ticks), deux Demain-9 tuent une Demain-9 en 0,5 à 0,6 s : c'est pourquoi le plafond est nécessaire.

| Coups pour tuer, avant → après les règles | 5 min (PVP-niveaux) | 15 min | 25 min | 25 min optimisé |
|---|---|---|---|---|
| Demain-9 → Demain-9 | 3 → 5 (2,0 s) | 2 → 4 (1,5 s) | 2 → 4 (1,5 s) | 2 → 4 (1,5 s) |
| Sévère → Demain-9 | 4 → 5 (2,0 s) | 3 → 5 (2,0 s) | 3 → 4 (1,5 s) | 3 → 5 (2,0 s) |
| Brèche → Sévère | 4 → 5 (2,0 s) | 3 → 4 (1,5 s) | 2 → 4 (1,5 s) | 2 → 4 (1,5 s) |
| Sévère → Brèche | 7 → 10 (4,5 s) | 6 → 9 (4,0 s) | 5 → 8 (3,5 s) | 5 → 8 (3,5 s) |
| Fantassin → Fantassin | 7 → 7 (3,0 s) | 6 → 7 (3,0 s) | 6 → 7 (3,0 s) | 7 → 7 (3,0 s) |
| Brèche → Demain-9 | 3 → 5 (2,0 s) | 2 → 4 (1,5 s) | 2 → 3 (1,5 s) | 2 → 4 (1,5 s) |
| *2 contre 1* : Demain-9 + Demain-9 → Demain-9 | 1,5 s | 1,2 s | 1,2 s | 1,2 s |
| *2 contre 1* : Sévère + Brèche → Brèche | 2,2 s | 1,7 s | 1,7 s | 1,7 s |

Scripts : `tools/balance/multijoueur/pvp/` (`ttk_pvp.py`, `rules_pvp.py`, `rules_half.py`, `rules_2v1.py`,
`rules_duel_cap.py`, `recul.py` ; ils importent le `sim.py` du GDD coop).

## Detailed Design

### D1. Modes par équipes possibles

Coût en **nuits de travail** (une nuit ≈ une session de développement assistée), **après** que la coop marche (réseau,
offres en réserve, réapparition, couleur de joueur : chantiers du GDD coop). Le socle commun à tous les modes (équipes
au-delà de `"hero"` / `"enemy"`, règles de combat PVP D3, `pvp.json`, écran de fin par équipe) coûte **4 à 5 nuits**
et n'est compté qu'une fois, dans la colonne « socle ».

| Mode | Boucle (30 s) | Durée | Ce qui le rend propre à Best Slayer | Coût (socle + mode) | Risques |
|---|---|---|---|---|---|
| **1. Débordement** (course PVE en parallèle + trolling) | Nettoyer sa moitié → gagner de la Rancune (plus si on nettoie vite) → l'envoyer chez l'adversaire (ennemis, malédictions) → l'adversaire déborde et son Fanal saigne ; Brèches d'invasion toutes les 3 min dès 2:30 | 15 – 20 min (mort subite à 20 min) | Réutilise **tout** le PVE (vagues, Élites, Pétard, objets, augments, forge). Le trolling dirigé est la mécanique centrale (Game Concept). Les duels de héros sont courts et choisis (invasions). | 5 + **8 à 9** | Contact direct limité aux Brèches (6 × 45 s = 22 % des 20 min) ; une équipe chanceuse au tirage fait « boule de neige » ; deux moitiés à 30 ennemis chacune = le budget de 60 (ADR-0012) ; jouable à 2v2 et même 1v1, salon court entre amis. |
| **2. Siège** (objectifs ennemis à détruire, vagues de sbires) | Les vagues PVE deviennent des sbires de chaque camp qui marchent vers les objectifs adverses ; on escorte, on défend, on se bat | 20 – 30 min | Une lecture possible de Gestion R2 (« objectifs ennemis à détruire »), façon MOBA ; la « foreuse de Vulcain » existe comme idée (GDD coop). | 5 + **14 à 20** | Le plus cher : l'IA doit viser une équipe et des structures, se repérer sur des voies, des sbires de deux camps ; un MOBA en petit à 2v2 est creux (peu d'interactions, longues marches) ; trouve son sens à 5v5, donc avec un public large (matchmaking). |
| **3. Manches courtes** (élimination) | Manche de 60 – 90 s, équipe éliminée = manche perdue ; entre deux manches, une offre par joueur (et une relance) ; premier à 4 manches | 8 – 12 min | Le build se construit d'une manche à l'autre (rogue-like en accéléré) ; idéal pour les Killers et pour régler le combat héros contre héros. | 5 + **3 à 4** | Le moins cher, mais expose tous les problèmes de A2 dès la 1re manche ; aucun PVE, donc moins « Best Slayer » ; la latence de l'hôte pèse sur chaque échange ; à 2v2 un joueur mort tôt attend la fin de manche. |
| **4. Roi de la colline** | Une zone se déplace toutes les 60 s ; des ennemis PVE y apparaissent aussi ; points par seconde de présence seule | 10 – 15 min | Mélange PVE et PVP dans un espace réduit ; les Pétards et les zones ont du sens. | 5 + **5 à 6** | Les zones de Sévère et la garde de Brèche dominent une petite zone (tortue) ; la lisibilité s'effondre (monstres + 4 héros + zones dans 10 m). |

**Recommandation pour le 2v2 entre amis : mode 1, Débordement.** Raisons :
- C'est le seul mode où le **trolling dirigé** est la boucle principale, pas un bonus.
- Il réutilise 80 % du jeu existant (vagues, IA, objets, forge), donc la puissance du PVE reste le plaisir du joueur.
- Les combats héros contre héros sont **rares et voulus** (Brèches) : les problèmes de A2 se règlent avec les règles D3
  sans bloquer la sortie, et l'hôte-joueur (avantage de latence) pèse peu sur un mode surtout PVE.
- Il fonctionne à 2v2, à 1v1 (test à deux) et grandit jusqu'à 4v4 (plafond de 60 ennemis réparti par moitié).

**Manches courtes** viennent en second, comme banc d'essai bon marché (3 à 4 nuits) des règles D3, et plus tard comme
mode « duel » pour les Killers. **Siège** reste la cible à 5v5, quand un public large et un serveur dédié existeront.

**Accord avec Gestion de partie R2** (« 2v2 à 5v5, objectifs ennemis à détruire ») : Débordement a bien un objectif
ennemi à détruire, le Fanal, par deux moyens à poids voisins : les invasions (coups directs) et la pression des envois
(débordement). R2 ne parle pas de sbires. Reste à confirmer que ce sens convient à Juan David (Q1).

**Détail des 8 à 9 nuits du mode** (en plus du socle) : arène coupée, Brèches et renvoi des envahisseurs (1,5) ; deux
déroulés de vagues sur la même graine dans le même hôte, 30 ennemis par moitié (1,5) ; Fanal, débordement, fin et
mort subite (1) ; Rancune, bonus de vitesse, trois premiers envois et Pétards envoyés (1,5) ; menu d'envois au clavier
et à la manette, avec confirmation (1) ; HUD des deux équipes : jauges de débordement, Rancune, compte à rebours des
Brèches (1) ; tests et captures (0,5 à 1,5).

### D2. Mode Débordement : règles

1. **Équipes et arène.** Deux équipes de 1 à 4 héros (2 par défaut). L'arène est générée en **miroir** (Arène R5) et
   coupée en deux **moitiés** par un mur central bas et infranchissable (grille de la Fonderie, ≤ 1,6 m : on voit
   l'autre moitié). Chaque moitié a son **Fanal** (structure à PV, au fond de la moitié), son anneau d'apparition et
   ses coffres. Deux **Brèches** (portails) traversent le mur, fermées hors des fenêtres d'invasion.
   *Lecture du Fanal, sans texte (2026-12-17)* : sa **flamme descend** dans la tour quand ses PV baissent (dans la
   lanterne à 100 %, au pied de la cage aux derniers PV, éteinte à 0) ; la **Faille monte** sur sa pierre avec la
   pression de la moitié (veines violettes par crans, tablettes de runes à 25, 50, 75 et 100 %). Réglages :
   `pvp.json > modes > debordement > fanal_look`.
2. **Vagues.** Chaque moitié a son propre déroulé de vagues, **tiré du même flux de graine** pour les deux équipes
   (mêmes compositions, mêmes Élites, mêmes affixes ; plus « aux mêmes moments » depuis le 2026-12-18, voir R2b). Échelle d'équipe : `M(N)` du GDD Vagues (F7)
   avec N = taille de l'équipe ; plafond d'ennemis vivants **30 par moitié** (60 au total, ADR-0012). Le rythme suit
   **l'horloge**, la même pour les deux équipes : une vague toutes les 71 s (65 s + 6 s de pause, valeurs PVE de
   `arena_waves.json`), même si la précédente n'est pas finie. On est donc vers la vague 17 à 20 min (PV des monstres
   ×12,7, GDD Vagues F1b), comme en PVE. ⚠ Une première version de ce document proposait une vague toutes les 40 s :
   vague 31 à 20 min, PV ×30,9 (`wave_composer.gd > health_multiplier`), sans Failles ni Autels pour suivre, donc un
   débordement certain. Les réglages vivent dans un bloc séparé `modes.debordement.waves` pour ne pas toucher au PVE.
   Ordre de grandeur (GDD coop A3, build sans Failles à 2 joueurs) : une vague se vide en 7 à 13 % de 65 s, soit 5 à
   9 s ; la pression vient donc surtout des envois et des héros absents (morts, en invasion). À vérifier par
   simulation (CA-P18).
2b. **Rythme par équipe (décision de Juan David du 2026-12-18, après une partie : « le temps d'attente est
   monstrueusement long »).** L'horloge commune laissait une minute vide après chaque vague vidée en 5 à 13 s. Désormais
   chaque moitié avance à son rythme : dès qu'elle est vide (file sortie, plus aucun monstre de sa vague en vie ni
   retenu ; les envois ne comptent pas), sa vague suivante arrive `early_break_s` = 6 s plus tard ; sinon au bout de
   `wave_duration` + `break_time` = 71 s comme avant. Chaque vague est tirée une seule fois, par la première équipe qui
   l'atteint, puis rejouée telle quelle pour l'autre (`pvp_wave_pacer.gd`). Une équipe rapide monte donc plus vite :
   monstres plus solides (PV de SA vague), plus de Rancune ; les envois se paient et se règlent à la vague de la moitié
   visée. La vague de la partie (boss commun, statistiques) est la plus avancée des deux. ⚠ À surveiller en partie :
   l'écart de vague entre équipes (boule de neige) et le PV des monstres vers 20 min pour l'équipe rapide.
3. **Débordement.** Quand une moitié compte plus de `seuil` ennemis vivants (18 par défaut), son Fanal perd des PV
   chaque seconde selon F-P9. Les ennemis ne visent pas le Fanal (pas de nouvelle IA) : c'est la **pression** qui
   blesse. Ils visent, selon la menace de l'IA (IA ennemie R4), **tout héros présent dans leur moitié**, défenseurs et
   envahisseurs compris : les monstres de chez soi gênent aussi l'envahisseur. Le HUD montre la jauge de débordement des
   deux équipes en haut de l'écran.
4. **Rancune.** Chaque monstre tué rapporte à l'équipe sa valeur d'XP en Rancune (Faucheur 2, Tireur 2, Tank 5,
   Pétard 1 ; Élite ×8), jauge **d'équipe** partagée. Les deux équipes reçoivent les mêmes vagues : sans bonus, elles
   gagneraient la même Rancune. La **vitesse** est donc payée à part (modèle *Tetris 99*) : une vague entièrement
   nettoyée avant l'arrivée de la suivante rapporte +50 % de sa Rancune ; une Élite tuée moins de 10 s après son
   apparition rapporte ×1,5. Elle se dépense en **envois** (D5) chez l'adversaire. Une équipe qui nettoie vite gagne
   donc deux fois : moins de pression chez elle, plus de Rancune.
5. **Brèches d'invasion.** À 2:30, puis toutes les 3 min (5:30, 8:30, 11:30, 14:30, 17:30), puis toutes les 2 min en
   mort subite, les deux Brèches s'ouvrent **45 s**, annoncées 10 s avant (son et bandeau) : 270 s de PVP direct sur
   20 min (22 %). Pendant ce temps, les héros peuvent passer dans l'autre moitié, frapper ses héros et son Fanal
   (F-P10 : dégâts fixes, **moitié moins si un défenseur vivant est à moins de 8 m**). À la fermeture, un envahisseur a
   3 s pour revenir, puis il est renvoyé chez lui (pas de mort).
   *Équilibre attaque / défense* : deux envahisseurs sans opposition retirent 270 PV (22 %) en 45 s ; avec un défenseur
   près du Fanal, 135 PV. Pendant ce temps, leur propre moitié vide déborde : jusqu'à 135 PV perdus (plafond de
   F-P9). Envahir à deux ne rapporte donc que si l'adversaire ne défend pas ; défendre à un et envahir à un est le choix
   normal. ⚠ Avec les premières valeurs de ce document (2 PV par coup, débordement plafonné à 10 % par minute), envahir
   à deux à chaque Brèche était la stratégie dominante (3 × 540 PV > 1 200).
6. **Fin.** Une équipe perd quand son Fanal tombe à 0. À 20 min : **mort subite**, le débordement fait double
   dégâts et les réapparitions s'allongent de 50 %. À 25 min, l'équipe dont le Fanal a le plus de PV (en %) gagne ;
   égalité exacte = match nul. *(proposition ; Gestion F4 prévoit une mort subite à 40 min pour un PVP plus long : ce
   mode a ses propres valeurs, données du mode.)*
7. **Mort.** Réapparition sans vies (Gestion R7) après `T_pvp` (F4, code existant), dans sa propre moitié, près du
   Fanal. Les offres en réserve s'ouvrent pendant la mort (GDD coop). Tant qu'un héros est mort, sa moitié se vide
   moins vite : mourir en invasion coûte cher, c'est voulu.
8. **Progression.** XP des monstres comme en coop (proximité 15 m, gemmes ÷ `M(N)`), plus la gemme d'élimination de héros
   (XP F, ×0,35). Or et forge par joueur (GDD coop, règle commune 6), forge accessible dans sa moitié seulement.
   **Pas de Faille, pas d'Autel** : ce sont les plus gros multiplicateurs de puissance (A2, K15) et ils rallongent la
   partie. Les points d'intérêt de la Faille servent d'emplacement aux Brèches.
   **Boss commun (décision de Juan David, 2026-12-13, remplace « pas de boss »)** : un boss au centre, atteint par les
   Brèches ouvertes (11:30 et 17:30, fenêtre de 45 s) ; les deux équipes se le disputent, l'équipe qui lui a infligé le
   plus de dégâts gagne les récompenses. Détail et chiffres : `audits/pvp-equilibrage-objets-rancune-2026-12-13.md` §3.6,
   réglages `assets/data/pvp.json > modes.debordement`. Choix 2026-12-13 : durée 20 min, 2v2 d'abord (3v3 au plus),
   catalogue d'objets propre au PvP (19 objets), grand menu d'envois, rattrapage par la Rancune.
9. **Héros.** Chaque héros une fois par équipe **(GDD)** ; le même héros peut être pris dans les deux équipes.
10. **Mutateurs.** 0 ou 1 mutateur, **le même pour les deux équipes** (Mutateurs, question 4 : « oui ») ; *Double
    Boss* reste exclu (le boss commun du centre suffit).

### D3. Règles de combat PVP (tous les modes)

Ces règles ne s'appliquent **qu'aux coups d'un héros sur un héros adverse** (et à leurs effets), sauf P-Dash, P-Ult
(jauge) et P-Soins, qui valent pour tout le mode. Héros contre monstres, monstres contre héros et structures gardent les
règles PVE. Chaque règle a sa clé dans `pvp.json` (Tuning Knobs).

| Règle | En une phrase | Résout |
|---|---|---|
| **P-i-frames** | Après un coup d'un héros, la victime est invulnérable 0,5 s **à cet attaquant** et 0,2 s à tous les héros ; elle ne perd jamais plus de 50 % de ses PV max en 1 s face aux héros. Les coups de monstres ont leur propre compteur (36 ticks, contre les monstres seulement). | K5 (2v1 récompensé sans mort en 0,5 s), garde l'anti-enchaînement, un monstre ne protège plus d'un héros |
| **P-Coup amorti** | Un coup compte en entier jusqu'à 15 % des PV max de la victime, à 40 % au-delà, et jamais plus de 35 %. | K6, A1 (TTK ≥ 3 coups) |
| **P-Armure** | L'armure réduit aussi le feu, la foudre et la Faille, avec moitié moins d'efficacité. | K7 |
| **P-Ténacité** | Chaque contrôle subi dans les 3 s divise le suivant par deux ; à partir du 3ᵉ, ni étourdissement ni annulation d'attaque ; un coup < 5 % des PV max n'annule jamais l'attaque. | K4 |
| **P-Recul** | Recul ×0,6, 4 m au plus. | K3 |
| **P-Dash** | Invulnérable 6 ticks seulement ; recharge ≥ max(60 % de la base ; durée du dash + 0,25 s ; 0,35 s) ; attaque en dash non invulnérable. | K1 |
| **P-Ult** | Préparation invulnérable 0,3 s au plus, visible ≥ 0,4 s ; jauge +1 par 5 % de PV perdus, gains sur les monstres ×0,5 ; 75 % conservés à la mort. | K2, K14 |
| **P-Soins** | Soins ×0,6 pendant 4 s après un coup d'un héros ; Second souffle une fois par vie, rechargé par une élimination de héros ou 120 s. | K8, K9 |
| **P-Réapparition** | Invulnérabilité de réapparition (2 s, Gestion F2) **coupée dès que le héros attaque** en PVP. | Empêche de réapparaître et frapper sans risque |

**Ce qu'on ne change pas** : la résolution d'un dégât (Combat F1) reste la même chaîne ; la couche PVP s'insère entre
l'étape 4 (armure) et l'étape 5 (arrondi) pour P-Coup amorti, et remplace l'étape 4 pour P-Armure. Le serveur fait
autorité (Combat R12) ; la compensation de latence reste celle de Combat F10 (décision 6 de `technique.md`).

### D4. Équilibrage séparé PVE / PVP

**Principe : une seule base de données, une couche de différences.** On ne recopie aucun objet ni aucun héros.
Le nouveau fichier `assets/data/pvp.json` (proposition) contient seulement ce qui change en PVP :

| Bloc de `pvp.json` | Contenu | Lu par (code à écrire) |
|---|---|---|
| `combat` | réglages de D3 (i-frames, coup amorti, armure, ténacité, recul, dash, ultime, soins, réapparition) | `Combat.apply` (étape 0 et 4-5), `player.gd` (`on_damage`, dash, ultime) |
| `stat_overrides` | bornes de stats propres au PVP, ex. `crescent_count_add.max: 6`. ⚠ Pas pour les recharges : `StatBlock` borne toutes les stats de recharge à [0,3 ; 2,0] en dur (`stat_block.gd`, `COOLDOWN_MIN`), donc le plancher du dash est une clé de `combat` lue dans `_dash_cooldown_total` | `StatBlock` (plafonds lus au lancement du mode) |
| `items` | par id : `banned: true`, `max_stacks`, ou `stats` de remplacement | `ItemDB.roll_choices` / `LootOffer` (filtre), `apply` (remplacement) |
| `uniques` | règles du générateur en PVP | générateur d'Uniques |
| `offers` | sources d'offres autorisées (`level`, `rift`, `altar`, `boss`) | `MatchServer` |
| `modes` | règles propres à chaque mode (Débordement : seuil, Rancune, Brèches, Fanal) | règles du mode |

Les modificateurs de stats PVP passent par `StatBlock.add_modifier` avec la source `mode:pvp`, comme les mutateurs
(interface `add_modifier` du GDD Stats, Mutateurs R5) : affichés dans la fiche Tab, jamais écrits en dur dans un système.

**Objets et augments en PVP** (proposition, ids de `loot_items.json`) :

| Objet | En PVP | Pourquoi |
|---|---|---|
| `cape_dernier_souffle` (Second souffle) | modifié (P-Soins) | K8 : une vie en plus par combat |
| `vampirisme_rouille` | `max_stacks: 3` | soins sans limite d'exemplaires |
| `finisher_explosif`, `gant_surcharge` | `max_stacks: 2` | effets empilables sans limite (GDD coop, recommandation 6) |
| `coeur_reacteur_maudit` (×1,5 dégâts en couche mult, −30 PV) | `damage_mult_x: 1.25` | le seul objet commun en couche multiplicative |
| `reflexes_vifs`, cartes de recharge du dash | inchangés, mais bornés par P-Dash | K1 |
| `blade_count_epique`, `crescent_count_epique`, `shard_count_add_*`, `ember_count_add_*` | bornés par `stat_overrides` (K12) | lisibilité |
| `aimant_rouille` | inchangé | sans effet sur le combat |
| Augments de kit | inchangés (déjà `max_stacks` 1 ou 2 sauf compteurs), soumis à D3 | ils font l'identité du build |

**Uniques procéduraux en PVP** : trois options, recommandation en premier.
- **A. Budget plafonné et normalisé** (recommandé) : 1 Unique par partie et par joueur (GDD Objets R9, ⚠ non appliqué
  par le code aujourd'hui), budget fixe de 6 points (au lieu de 6 à 8), stat principale en couche **additive** (`add`)
  au lieu de multiplicative, effet ≤ 2 points. L'Unique reste inédit (nom, combinaison) mais vaut un épique. Effet
  joueur : l'Unique est une bonne surprise, jamais une victoire automatique.
- B. Bannis en PVP : le plus sûr, mais on retire l'un des crochets du jeu (Game Concept, Unique Hook).
- C. Identiques au PVE : variance énorme (un Unique ×1,3 de dégâts en couche mult se multiplie à tout le reste).

**Progression dans une partie PVP** :

| Élément | Débordement | Manches courtes | Commun avec la coop ? |
|---|---|---|---|
| Niveaux | XP des monstres + éliminations | 2 niveaux par manche, fixes, pas d'XP | Courbe de XP F2 **(GDD)** |
| Éliminations | gemme `coût(L victime) × 0,35`, +25 % si la victime a ≥ 3 niveaux de plus **(GDD)** | rien (la manche est le prix) | — |
| Offres | niveau seulement ; tirées à la montée de niveau, en réserve, touche C / LB, sans pause | 1 offre par joueur entre deux manches (10 s, pause de manche) | **Oui** : réserve, tirage au level-up, flux `loot:<slot>`, relances par joueur |
| Or et forge | par joueur, forge dans sa moitié | pas de forge | **Oui** (forge par joueur) |
| Failles, Autels, boss | non | non | non (PVE seulement) |
| Mort | `T_pvp` (F4) | éliminé jusqu'à la manche suivante | réapparition sans vies (coop F3, PVP F4) |

**Ce qui est commun avec la coop** (à ne coder qu'une fois) : équipes et emplacements, réserve d'offres sans pause,
offres tirées côté serveur, XP par proximité, forge et butin par joueur, réapparition par héros, couleur de joueur (L5
du GDD coop), effets alliés en anneaux, absence de tir ami, micro-pause locale (Combat F9).

**Objets spéciaux PvP : ce qui est codé (2026-12-14)**. En partie PvP (`team_mode == "pvp"`), la 3e carte de chaque
offre de niveau (et de ses relances) devient un objet spécial de `pvp_items.json`, tiré par rareté 50/35/15 parmi les
raretés qui ont un objet disponible, dans le flux de l'offre, en respectant `copies` (`src/gameplay/items/pvp_items.gd`,
branché dans `MatchServer._roll_offer`) ; PvE et récompenses de boss inchangés. Effets dans
`src/gameplay/items/pvp_item_behaviors.gd` (règles pures testées, P-Ralenti, P-Bouclier, P-Soins-objets) : 18 objets
proposés. **Cape de fumée** reste `enabled: false` (P-Furtif demande une invisibilité répliquée). Écarts assumés :
Sablier fêlé n'accélère que le déplacement de l'équipe (pas la cadence ni les monstres de la moitié) ; Bouclier du
dernier coup n'a ni l'immunité d'étourdissement ni le repli « +20 PV max » ; Garde brisée ne compte pas pour
P-Ténacité (pas encore codée) ; Poche profonde remplace la chance de 12 % par un accumulateur sans tirage.

**Offre PvP structurée : ce qui est codé (2026-12-15)**. En partie PvP, une offre de niveau complète = 1 carte
d'attaque (Puissance, Cadence, Canalisation, Recharge, Précision) + 1 carte de défense (Vitalité, Armure, Vitesse,
Réflexes) + 1 carte spéciale (`PvpItems.roll_level_offer`, appelée par `MatchServer._roll_pvp_offer`). Cartes de base
`pvp_items.json > base_cards` (ids `_pvp`, valeurs de l'audit §2.4, sans effet), rareté tirée par carte (50/35/15),
jamais épique ni au-dessus, sans Chance. Plafonds cumulés `base_caps` : carte au plafond non proposée, prise rognée au
reste. Augment de kit (`kit_offer_chance`) : remplace l'attaque ou la défense de même rareté (≤ `kit_max_rarity`),
jamais la spéciale. Protection : après `pity_after_offers` offres sans rare, la carte d'attaque est au moins rare ;
sans spéciale disponible, place spéciale = carte de base, de rareté +1 dès la 2e offre de suite
(`special_fallback_after`). Récompenses de boss : chemin PvE. Critique héros contre héros : ×(1 + 0,5 × (crit_damage −
1)), soit ×1,5 (`pvp.json > combat.crit_damage_ratio`). Écarts : Aimant (`pickup_radius_add`) non proposé (ni attaque
ni défense) ; les cartes de base gardent leur `family` (icône), donc comptent pour les transformations de famille comme
les cartes PvE qu'elles remplacent ; relance d'une seule carte (carte au maximum) : dernière carte d'une offre tirée.

### D5. Trolling dirigé contre l'équipe adverse

**Règle d'or (GDD Game Concept et Combat R9)** : aucune action de troll ne peut toucher, gêner ou voler un allié. Tout
envoi part **chez l'adversaire** ; un Pétard envoyé ne blesse que l'équipe visée ; une explosion de Pétard de vague
créditée **épargne l'équipe du héros crédité**.

**Actions de troll** (Débordement ; coûts en Rancune, recharge d'équipe 10 s entre deux envois) :

| Action | Coût | Effet chez l'adversaire | Lisibilité |
|---|---|---|---|
| **Meute** | 20 | 4 Faucheurs de la vague en cours, au bord de leur anneau | portail en **losange**, dans la couleur adverse (rose vu de l'équipe visée), 2 s avant l'arrivée, bannière de l'équipe qui envoie. Pas de violet : il est réservé à la Faille |
| **Tir de barrage** | 25 | 3 Tireurs | idem |
| **Mur** | 30 | 1 Tank | idem |
| **Pluie de Pétards** | 30 | 5 Pétards près du héros adverse le plus proche de son Fanal. Ils portent `owner_team` = équipe qui envoie : les tuer pendant la mèche ou les repousser ne les retourne pas, ils ne blessent que l'équipe visée (et les monstres) | portail + sifflement ; mèches visibles ; seule façon de s'en protéger : s'éloigner ou les tuer **avant** que la mèche s'allume |
| **Champion** | 80 | 1 Élite avec un affixe **choisi** (Rapide, Blindé, Incendiaire, Instable) | icône d'affixe annoncée aux deux équipes |
| **Malédiction : Brouillard** | 40 | 15 s de *Nuit Néon* dans leur moitié (mutateur existant) | voile, bandeau « Maudits par … » |
| **Malédiction : Chair lourde** | 40 | 12 s : saut et dash −20 % de distance (pas de recharge plus longue : on ne retire pas le dash) | icône sur les héros visés |
| **Cadeau empoisonné** | 15 | un coffre marqué de la couleur de l'équipe qui l'envoie, avec un ruban et un crâne, apparaît chez l'adversaire. L'ouvrir : 60 % de chances d'or (10 × niveau moyen), 40 % de 3 Pétards envoyés (`owner_team` de l'envoyeur, comme la Pluie). L'ignorer 20 s : il explose comme 1 Pétard envoyé. | toujours reconnaissable, jamais déguisé en vrai coffre ni en gemme |
| **Pétard renvoyé** | gratuit | pendant une Brèche, un **Pétard de vague** repoussé dans l'autre moitié explose sur l'équipe adverse ; crédit au héros qui l'a repoussé (code `blast_credit`, 2 s). Un Pétard envoyé ne se renvoie pas | trajectoire visible, crédit affiché (« Pétard de … ») |
| **Emotes** | gratuit | roue de 4 emotes, danse sur la stèle d'un adversaire tué, tag (graffiti) sur le Fanal adverse | visibles des deux équipes ; une emote toutes les 3 s et 5 par 30 s au plus ; option « masquer les emotes adverses », qui masque aussi les danses sur les stèles et les tags |

**Limites** : au plus 8 ennemis envoyés vivants en même temps dans une moitié ; les ennemis envoyés **comptent** dans le
débordement (c'est le but) mais **ne rapportent pas** de Rancune à celui qui les tue (sinon on se renvoie la balle à
l'infini) ; ils rapportent leur XP normale. Une malédiction ne peut pas être relancée sur la même équipe avant la fin de
la précédente.

**Règles anti-abus** (jamais contre ses alliés) :
- **Pas de tir ami** **(GDD + code)** : ni dégâts, ni recul, ni étourdissement entre alliés, zones comprises.
- **Pas de blocage d'allié** (proposition) : les héros d'une même équipe se traversent ; seuls les adversaires se
  bousculent. Aucun objet ni compétence ne pose d'obstacle qui gêne un allié.
- **Pas de vol de butin** **(GDD Monnaies R3)** : or, matériaux et offres sont individuels ; les gemmes d'XP partagées
  par proximité ; un adversaire en invasion ne ramasse rien chez l'autre (ni gemme ni or).
- **Pétard et explosions** : un Pétard envoyé ne blesse que l'équipe visée, quel que soit son tueur. Un Pétard de vague
  dont l'explosion est créditée à un héros ne blesse jamais ses alliés. Une explosion non créditée blesse tout le monde
  (c'est un monstre).
- **Envois** : seulement vers la moitié adverse. Un envoi de 30 Rancune ou moins part dès qu'un joueur le choisit ; au-delà
  (Champion, malédictions), un **2e membre de l'équipe doit confirmer** dans les 5 s (en équipe de 1, pas de
  confirmation) : un allié ne peut pas vider seul la réserve commune (anti-sabotage). Le serveur refuse un 2e envoi
  pendant la recharge.
- **Emotes** : sans effet de jeu, sans son plein écran, jamais au-dessus de la tête d'un allié ; un joueur peut couper
  les emotes de l'adversaire.

**Implémenté le 2026-12-15 (Claude, `/bs-avance`)** — malédictions et cadeau dans `debordement_director.gd`, réglages
`pvp.json > modes.debordement > curses / gift`. Choix faits seuls, à valider : Brouillard = la Nuit néon tombe en fondu
(1,2 s) sur l'écran des joueurs de l'équipe maudite (leur moitié : hors Brèche ils y sont tous) ; Chair lourde = saut
et dash ×0,8 par les stats `jump_velocity_mult` et `dash_speed_mult` (durée en l'air et distance de dash −20 %),
signe = chaînes lestées aux chevilles et écailles de rouille, couleur de l'équipe qui maudit ; cadeau = caisse de fer
noirci (ni bois ni or), ruban de l'envoyeur, crâne, mèche qui raccourcit, posé à 14 m du centre devant les défenseurs
(couloirs z 0 / +8 / −8), ouvert au contact par l'équipe visée seulement ; l'explosion d'un cadeau ignoré ne blesse que
l'équipe visée (dégâts du Pétard × vague × rattrapage). Prix : `troll_costs` du 2026-12-13 (15 / 15 / 5 × s(w)), pas
ceux du tableau ci-dessus. Pas encore fait : mini-boss envoyable.

**Confirmation d'un allié : faite le 2026-12-16 (lot 5, CA-P17).** Un envoi dont le prix dépasse
`pvp.json > modes.debordement > confirm.above_rancune` (30), demandé dans une équipe de 2 ou plus, attend l'accord d'un
allié pendant `confirm.window_s` (8 s, relevé de 5 s après relecture : lire, puis appuyer) ; rien n'est débité avant.
Un allié bot confirme seul après `confirm.bot_delay_s` (1 s) ; une équipe de bots seuls ne s'attend pas ; le demandeur
ne se confirme pas lui-même ; sans accord, l'envoi est annulé (« aucun allié n'a confirmé à temps »). Code :
`DebordementRules.send_needs_confirm / confirm_open`, `debordement_director.gd > request_send / confirm_send /
cancel_pending`. Côté HUD : demande au centre bas avec barre de temps, Entrée / A confirme menu fermé. L'affixe du
Champion se choisit dans le menu (↑ ↓) et est annoncé aux deux équipes.

**Rapport avec le système 30 (Emotes & trolling)** : ce document définit le trolling **qui change la partie**
(Rancune, envois, Pétard, cadeau), qui appartient aux règles du mode (système 23). Le système 30 garde la partie
**cosmétique** : catalogue d'emotes, tags, danses, roue de communication, sons de raillerie et réglages pour les
masquer. Il lira l'événement `troll_sent(équipe, action)` pour ses sons et bandeaux.

### D6. Lisibilité et équité

**Couleurs d'équipe face aux couleurs réservées.** Le rouge (corps à corps), le vert acide (tirs), l'orange (feu,
explosions), le bleu électrique (foudre), le violet (Faille) et l'or (récompenses) sont pris. Les équipes ne peuvent
donc pas être « rouge contre bleu ».

| Option | Alliés | Adversaires | Pour | Contre |
|---|---|---|---|---|
| **A. Relative, forme d'abord** (recommandé) | contour blanc froid `#e8f6ff`, anneau fin au sol | **losange** au-dessus de la tête, contour **rose** `#ff6fd8` | chaque joueur voit toujours « clair et anneau = avec moi, losange = contre moi » ; la forme porte l'information, la couleur la renforce (daltonisme) | le rose est proche du magenta épique `#FF3FA4` (Art Bible) : il ne sert que sur les **objets**, jamais sur un personnage ; à vérifier en capture |
| B. Absolue | Équipe Ivoire | Équipe Rose | simple à commenter (« les Roses gagnent ») | on doit se rappeler de son camp |
| C. Formes seulement | anneau | losange | aucune couleur prise | trop faible dans la mêlée |

Les **couleurs de joueur** du GDD coop (L5 : blanc, rose `#ff8ad8`, cyan pâle, sable) servent au nom et au portrait. ⚠ Le
rose du J2 est presque celui des adversaires (écart de couleur ΔE ≈ 15, ≈ 7 en deutéranopie, mesure de la relecture du
2026-11-21) : **en PVP, le rose est retiré des couleurs de joueur** et réservé aux adversaires ; le J2 prend gris perle
`#c8ccd4`. Le contour suit l'option A, la couleur de joueur reste sur le nom.

**Effets adverses visibles** :
- Les effets d'un héros adverse gardent leur couleur de famille (Sévère orange, Brèche violet) et se reconnaissent
  **d'abord par la forme** : anneau extérieur en tirets et petits losanges sur le bord, jamais un disque plein. Le liseré
  rose s'y ajoute, mais il se distingue mal du violet de Brèche en protanopie : il ne porte jamais seul l'information.
- ⚠ La traînée de l'épée du Fantassin est **bleue** (Héros, armes du 2026-11-12) alors que le bleu électrique est réservé
  à la foudre. En PVE, c'est toléré ; en PVP, un Fantassin adverse se lit comme de la foudre. Proposition : liseré rose
  adverse, ou traînée blanche du Fantassin (décision art).
- Les **gros coups** (finisher, ultime, Poussée chargée) d'un adversaire ont un télégraphe au sol ≥ 0,4 s, comme les
  ennemis (P-Ult).
- Les marques de Rouille et de Demain-9 posées sur soi s'affichent sur son propre héros et sur sa barre de vie.

**Latence** : l'hôte joue à 0 ms et voit tout plus tôt. Tant qu'il n'y a pas de serveur dédié, le PVP reste en
**parties personnalisées entre amis** (`technique.md`, décision 4 a) avec un badge « hôte » visible. Compensation de
latence : 150 ms au plus, interpolation réduite à ≈ 66 ms en PVP (décision 6 c). Débordement limite le problème : la
plupart des coups touchent des monstres. Le classé (système 32) exigera un serveur dédié.

**Mort, réapparition, retour en jeu** :
- Caméra sur le tueur 2 s, puis vue de sa moitié ; le délai `T_pvp` est affiché ; les offres en réserve s'ouvrent.
- **Comeback** (système 17, non commencé ; propositions minimales) : prime de +25 % sur un adversaire de 3 niveaux de
  plus **(GDD)** ; l'équipe dont le Fanal est sous 40 % gagne +20 % de Rancune ; le débordement ne retire jamais plus
  de 15 % des PV du Fanal par minute avant la mort subite (plafond de F-P9). Aucune aide qui récompense le fait de
  perdre exprès.

### D7. Mode Manches de la Faille : règles (2026-12-20)

**Statut :** choix de Juan David du 2026-12-20 (option B du comparatif, Claude Doc « Mode PvP pour Best Slayer »),
codé en plus du Débordement, qui reste tel quel. Valeurs revues par un game designer et un concepteur de systèmes
extérieurs (2026-12-20). C'est le mode 3 de D1 (« Manches courtes »), enrichi d'une Faille qui se referme, d'une Braise
au centre et d'un Gardien. Réglages : `pvp.json > modes.manches` ; règles pures : `manches_rules.gd` ; directeur :
`manches_director.gd` ; interface : `manches_hud.gd` ; arène : `src/levels/pvp/manches_arena.tscn` (cour de La
Fonderie telle quelle).

**Boucle.** 2v2 en manches courtes, première équipe à `rounds_to_win` (4) manches. Une manche : intro (3 s, héros
figés à leur départ, face à face à x = ±12 m, écartés de 5 m) → combat → fin de manche (4 s) → préparation (18 s, ou 4 s si toutes les
offres sont choisies) → manche suivante. Entre deux manches, tout le monde revient à son départ, PV pleins.

**Règles d'une manche (F-M1 à F-M6) :**
- **R1. Pas de réapparition.** Un héros mort reste à terre jusqu'à la fin de la manche. Exception : **un relèvement
  par équipe et par manche** (stèle, un allié 2 s à moins de 2 m, chaque coup reçu par le sauveteur ajoute 0,75 s ;
  retour à 50 % des PV), jamais après 30 s de combat.
- **R2. La Faille se referme.** Cercle de 18 m de rayon jusqu'à 12 s, puis jusqu'à 7 m à 40 s (rideau violet vertical,
  jamais de cercle au sol). Dehors : 7 % des PV max par seconde, +0,4 point par seconde de fermeture, par pas de
  0,25 s, sans armure. Annonce 5 s avant.
- **R3. La Braise du centre** s'allume à 20 s. Une équipe **seule** à moins de 3,5 m la remplit en 5 s (×1,25 plus
  vite à deux) ; les deux équipes : figée ; personne : retombe de 15 % par seconde. L'équipe qui la remplit gagne la
  manche. Se tenir sur la Braise adverse la vide au moins aussi vite qu'elle retombe seule.
- **R4. Le Gardien.** À 10 s, un Tank élite neutre (PV ×1,2), nommé « Gardien de la Faille », sort à 10 m du centre, au nord ou au sud selon la
  manche (loin des deux départs). L'équipe qui l'achève gagne +15 % de dégâts pendant 12 s. Ni XP ni butin.
- **R5. Prolongation.** À 45 s : la Braise se prend en 3 s et ne retombe plus, la Faille blesse de 10 points de plus par
  seconde. Après 15 s de prolongation : l'équipe à la plus grande part de PV gagne (écart < 2 % : manche nulle).
- **R6. Verdict, dans l'ordre :** les deux équipes tombent ensemble = manche nulle ; une équipe éliminée = perdue ;
  Braise pleine ; fin de prolongation.

**Rythme (revue AAA du 2026-12-21).** Un 2v2 se règle en 15 à 25 s (temps pour tuer de 1,8 à 7,2 s selon A1, 4 s
pour se rejoindre) : la première version (manche de 75 s, Faille à 30 s, Gardien à 35 s, Braise à 40 s) arrivait après
la fin du combat. Les objectifs tombent maintenant pendant le combat (Gardien 10 s, Faille 12 s, Braise 20 s), sur le
modèle des manches de 40 s du mode Gunfight de CoD. Cible à mesurer en partie d'essai : manche médiane de 30 s.

**Match (F-M4).** Première à 4. Après 7 manches, la meilleure équipe gagne ; à égalité, on rejoue jusqu'à ce qu'une
équipe mène : jamais de match nul. Une manche nulle ne donne aucun point.

**Offres (F-M5).** 2 offres avant la manche 1, puis 1 à chaque joueur, gagnant ou perdant (pas de bonus au perdant :
la revue systèmes montre qu'à 3-0, ×2 offres au perdant le rendait favori). Revue AAA du 2026-12-21 (modèle : Arena de LoL) : une
seule rareté par préparation, tirée dans un flux commun, la même pour les quatre joueurs (`offers.shared_rarity`) ;
une seule relance par match (`offers.rerolls`). La réserve se range à l'intro (les offres non prises reviennent à la
préparation suivante). Pas d'XP ni d'offre de montée de niveau
dans ce mode. La réserve s'ouvre seule au début de la préparation.

**Interface (revue AAA du 2026-12-21).** Nom et barre de vie (traînée claire) au-dessus de chaque autre héros, à la
couleur de son équipe, écartés en hauteur quand ils se touchent (les noms 3D de la coop sont masqués) ; barres de vie
des quatre héros de part et d'autre de la plaque ; intro en face-à-face (« Vous + Sévère VS Brèche + Demain-9 »),
sans chrono en double ; coup décisif d'une élimination : gel des deux corps 220 ms, secousse, éclair à la couleur du
vainqueur, impact sonore, puis la bannière 0,45 s plus tard (jamais `Engine.time_scale`, ADR-0005) ; Gardien nommé
« Gardien de la Faille », repéré en violet, bonus affiché sous la plaque avec son temps restant ; balle de match :
bord de la plaque qui bat et ligne permanente ; couronne de petites flammes debout au bord de la zone de la Braise
(pas de cercle au sol) ; sons propres au mode (`audio.json > manches_*`, provisoires). Réglages :
`hud.json > manches_hud`.

**Interface (première version).** Plaque du haut (score en grand + une barrette par manche, numéro de manche, chrono de la phase, état de
la Faille), barrettes des héros vivants, jauge de la Braise, bannières (Manche n, Combattez, Manche gagnée / perdue
avec la raison, Balle de match, Gardien, Prolongation, Allié relevé), compte à rebours 3-2-1, voile violet au bord
de l'écran hors de la Faille, repère au-dessus de chaque autre héros (allié froid, adversaire chaud). Écran de fin :
le même que le Débordement, avec « Manches 4 / 4 » et le détail élimination / Braise / prolongation.

**Hors de cette première version :** partie en ligne (invité réseau) ; plancher de rareté des offres du perdant et
réduction des cartes de PV dans ce mode (`offer_stat_mult`, revue systèmes) : à mesurer d'abord en partie d'essai.

## Formulas

Toutes les formules marquées « P- » ne s'appliquent qu'aux coups **d'un héros sur un héros adverse**. Ticks à 60 Hz.

**F-P1 — Armure en PVP (P-Armure, remplace l'étape 4 de Combat F1)**

```
physique        : r = min(A / (A + 100) ; 0,6)
feu/foudre/Faille : r = min((A / 2) / (A / 2 + 100) ; 0,6)
D4 = D3 × (1 − r)
```
`A` = armure de la victime (0 – 150, `stats.json`). Plage de `r` : 0 à 60 % (physique), 0 à 43 % (autres types).
*Exemple* : Brèche à 124 d'armure (15 min) prend un coup de feu de 100 : `62 / 162 = 0,38` → 62 dégâts (avant : 100).

**F-P2 — Coup amorti (P-Coup amorti, entre l'étape 4 et l'étape 5 de Combat F1)**

```
seuil = s × PVmax(victime)
D' = min(D4 ; seuil) + β × max(0 ; D4 − seuil)
D'' = min(D' ; c × PVmax(victime))
```
`s` = 0,15 (0,10 – 0,25), `β` = 0,4 (0,2 – 0,6), `c` = 0,35 (0,25 – 0,5). Il faut donc au moins `ceil(1 / c)` = 3
coups pour tuer. Un dégât « doux » (zone) passe aussi par cette formule.
*Exemple* : finisher de Demain-9 optimisé à 25 min (≈ 583 avant armure) sur un Fantassin optimisé (511 PV, 138
d'armure, physique : `r` = 0,58 → 245) : seuil 76,7 ; `D' = 76,7 + 0,4 × 168 = 144` ; plafond 179 → **144** (28 % des PV).

**F-P3 — Invulnérabilité de récupération en PVP (P-i-frames)**

Après un coup non doux du héros `X` sur la victime `V` au tick `k` :
```
V ignore X jusqu'au tick k + 30            (0,5 s, i_frames_per_attacker)
V ignore tout héros jusqu'au tick k + 12    (0,2 s, i_frames_global)
perte_1s = PV perdus par V face aux héros sur les 60 derniers ticks
dégât accepté = min(D'' ; max(0 ; 0,5 × PVmax(V) − perte_1s))   (hero_burst_cap_per_s)
```
**Deux compteurs séparés** : un coup de monstre donne 36 ticks d'invulnérabilité **contre les monstres seulement**
(Combat F6, inchangé en coop) ; un coup de héros donne les fenêtres ci-dessus **contre les héros seulement**. Un monstre
ne protège donc plus un envahisseur des héros adverses, et un héros ne protège pas sa victime des monstres.
*Exemples* : en 2v1, A frappe à t = 0 et B à t = 0,2 s : les deux coups comptent ; seul, A ne peut retoucher qu'à 0,5 s.
Deux Demain-9 sur une Demain-9 à 25 min : sans le plafond par seconde, 0,5 à 0,6 s ; avec, **1,2 s**. Duel : 1,5 à 4 s.
Minimum garanti : une victime à pleins PV survit au moins 1 s face aux héros (deux fois 50 %).

**F-P4 — Ténacité (P-Ténacité)**

```
k = nombre de contrôles subis par V dans les 3 dernières secondes
étourdissement = round(15 × 0,5^k) ticks   (k ≥ 2 → 0)
annulation d'attaque si D'' ≥ 0,05 × PVmax(V) ET k < 2
```
*Exemple* : 3 coups en 1,2 s → 15, puis 8, puis 0 tick d'étourdissement ; le 3e coup n'annule pas non plus l'attaque de la
victime, qui peut riposter. Un tesson de 8 sur 300 PV (2,7 %) n'annule jamais l'attaque.

**F-P5 — Recul en PVP (P-Recul)**

```
K' = min(m_k × K ; K_max)     v₀ = K' × (1 − kr)
freinage : 30 m/s² pendant les 15 ticks d'étourdissement, puis 60 m/s² au sol   (player.gd, code actuel)
distance ≈ v₀ × 0,25 − 0,94 + max(0 ; v₀ − 7,5)² / 120        (si v₀ ≥ 7,5 m/s ; sinon v₀² / 60)
```
`m_k` = 0,6, `K_max` = 17 (distance max 4,0 m). Distances calculées au tick (`recul.py`), sans le petit saut de 3 m/s.
*Exemples* : Citadelle de Brèche K 36 → 17 → 4,0 m (avant 14,5 m) ; Couronne de Sévère K 24 → 14,4 → 3,0 m (avant
7,1 m) ; finisher du Fantassin K 14 → 8,4 → 1,1 m (avant 2,8 m). ⚠ Combat F5 (`v² / 60`) ignore le freinage plus fort
après l'étourdissement : il donne 21,6 m au lieu de 14,5 m pour K 36. À corriger dans le GDD Combat.

**F-P6 — Dash en PVP (P-Dash)**

```
ticks_invulnérables = min(ticks_dash ; 6)
recharge = max(recharge_base × dash_cooldown_mult ; 0,6 × recharge_base ; ticks_dash / 60 + 0,25 s ; 0,35 s)
cycle (ticks) = max(ceil(recharge × 60) ; ticks_dash + 1)     (un dash ne part pas pendant un dash, code)
part_invulnérable_max = ticks_invulnérables / cycle
```
Le plancher s'applique dans `_dash_cooldown_total` (une seule clé `combat.dash_cooldown_floor_*`), pas dans `StatBlock`.

| Héros (dash) | Recharge de base | Plancher PVP | Part max avant (code, plancher ×0,3) | Part max après |
|---|---|---|---|---|
| Fantassin (9 ticks) | 0,70 s | 0,42 s | 9 / 13 = 69 % | 6 / 26 = 23 % |
| Brèche (6 ticks) | 1,00 s | 0,60 s | 6 / 18 = 33 % | 6 / 36 = 17 % |
| Sévère (9 ticks) | 0,80 s | 0,48 s | 9 / 15 = 60 % | 6 / 29 = 21 % |
| Demain-9 (10 ticks) | 0,50 s | 0,42 s | 10 / 11 = **91 %** | 6 / 25 = 24 % |

**En PVE** (question Q6) : le seul plancher « durée du dash + 0,25 s », sans les 6 ticks, ramène Demain-9 de 91 % à
10 / 25 = 40 %, le Fantassin de 69 % à 9 / 24 = 38 %, Sévère de 60 % à 38 %, Brèche de 33 % à 6 / 21 = 29 %.

**F-P7 — Ultime en PVP (P-Ult)**

```
invulnérabilité de préparation = min(windup ; 0,3 s)
télégraphe adverse = max(windup ; 0,4 s)        (le coup part à la fin du télégraphe si windup < 0,4 s)
gain = +1 par tranche de 5 % de PVmax(V) perdus   (au lieu de +1 par 5 dégâts)
gains sur les monstres (gain_hit 0,5, gain_kill 1) × 0,5
jauge après la mort = 0,75 × jauge
```
*Exemple* : Demain-9 (windup 0,25 s) : invulnérable 0,25 s, télégraphe 0,4 s ; Sévère (1,0 s) : invulnérable 0,3 s
puis vulnérable 0,7 s. Perdre 100 % de ses PV donne 20 points de jauge, à tout niveau.

**F-P8 — Soins en PVP (P-Soins)**

```
soin_effectif = soin × (0,6 si V a reçu un coup d'un héros depuis moins de 4 s, sinon 1)
Second souffle : 1 fois par vie ; rechargé par 1 élimination de héros ou après 120 s ; invulnérabilité 0,75 s
```
*Exemple* : riposte du Second souffle, 200 dégâts infligés × 0,6 × 0,6 = 72 PV (avant 120).

**F-P9 — Débordement (mode 1)**

```
P = max(0 ; n_vivants − seuil)
hors mort subite : perte_Fanal (PV/s) = min(d × P ; 20 % des PV du Fanal par minute)
en mort subite   : seuil = max(plancher ; seuil − baisse × minutes de mort subite)
                   perte_Fanal (PV/s) = min(d × P × 2 + usure ; 35 % des PV du Fanal par minute)
                   usure = 25 % des PV du Fanal par minute, pour les deux équipes
```
`seuil` = 22 (18 – 24), `d` = 0,6 PV/s par ennemi (0,4 – 0,6), `plancher` = 12, `baisse` = 3 par minute, Fanal
1 200 PV, plafond de 30 ennemis par moitié (valeurs du lot 2, 2026-12-16).
*Exemple* : 24 ennemis vivants → P = 2 → 1,2 PV/s = 72 PV par minute (6 %). Moitié pleine (30) → 4,8 PV/s, plafonné à
4 PV/s (20 % par minute). Une moitié laissée vide pendant une Brèche (45 s) perd au plus 180 PV.
*Mort subite* : à 17:00 le seuil vaut 16 ; 20 ennemis → 0,6 × 4 × 2 + 5 = 9,8 PV/s, plafonné à 7 PV/s. Une moitié
propre ne perd que l'usure (5 PV/s) : la marge entre deux équipes est de 2 PV/s au plus.

**F-P10 — Dégâts d'un héros sur un Fanal**

```
perte = min(dégâts après armure ; 1 PV) par coup × (0,5 si un défenseur vivant est à moins de 8 m de son Fanal)
au plus 3 coups comptés par seconde et par héros
```
Un héros seul retire 3 PV/s au plus (1,5 s'il est défendu) ; deux envahisseurs sans opposition pendant toute une Brèche
(45 s) : 270 PV (22 %) ; défendus : 135 PV. Indépendant du build, pour que le Fanal ne fonde pas en 2 s face à 3 000
DPS. Six Brèches sans aucune défense : 1 620 PV > 1 200, donc ne jamais défendre perd la partie, mais défendre à un suffit
à rendre l'invasion à deux à peu près neutre (135 PV infligés contre 180 PV de débordement au plus subis chez soi,
valeurs du lot 2).

**F-P11 — Rancune**

```
gain = xp(type) × (8 si Élite, sinon 1) × (1,5 si Élite tuée < 10 s après son apparition)
       (enemies.json : Faucheur 2, Tireur 2, Tank 5, Pétard 1)
bonus de nettoyage = + 0,5 × Rancune de la vague, si elle est vidée avant le départ de la suivante
coût(action, w) = coût_base(action) × budget(w) / budget(1)
budget(w) = 12 + 1,3 (w − 1) + 0,05 × max(0 ; w − 6)²     (GDD Vagues F1, F1b ; arena_waves.json)
```
Les ennemis envoyés ne rapportent pas de Rancune. *Exemple* : vague 15, `budget` = 12 + 18,2 + 4,05 = 34,25, soit
×2,85 : la Meute coûte 57 Rancune, l'Élite d'une vague 15 en rapporte 16 (Faucheur Élite, 2 × 8), 24 si elle tombe en
moins de 10 s. Deux équipes qui jouent les mêmes vagues ne gagnent donc pas la même Rancune : la plus rapide envoie plus.

**F-P12 — Gemme d'élimination (GDD XP, rappel)**

```
coût(n) = 2n + 2 + 7 × max(0 ; n − 5)
gemme = coût(L_victime) × 0,35 × (1,25 si L_victime − L_tueur ≥ 3)
```
*Exemple* : victime niveau 8 → 39 × 0,35 = 13,7 XP ; tueur niveau 5 → × 1,25 = 17,1 XP.

**F-P13 — Réapparition (GDD Gestion F4, code `pvp_respawn_seconds`)**

```
T_pvp = min(6 + 0,6 L + 0,3 t ; 30) s       × 1,5 en mort subite (Débordement, proposition)
```
*Exemples* : (L 8, 5 min) → 12,3 s ; (L 14, 15 min) → 18,9 s ; (L 18, 20 min, mort subite) → 22,8 × 1,5 = 34,2 s.
⚠ Le plafond de 30 s ne joue plus en mort subite : c'est voulu (la partie doit finir), à confirmer.

## Edge Cases

| Situation | Ce qui se passe |
|---|---|
| Les deux Fanaux tombent au même tick | Match nul. Écran de fin « Égalité », statistiques enregistrées comme un nul. |
| Un Pétard de vague repoussé par A explose au milieu des alliés de A | Les alliés de A ne prennent rien (explosion créditée à A) ; les adversaires et les monstres prennent les dégâts. |
| Un héros de l'équipe visée tue un Pétard envoyé pendant sa mèche | Il explose quand même sur l'équipe visée (`owner_team` de l'envoyeur) : le crédit au tueur ne vaut que pour les Pétards de vague. Le tuer **avant** que la mèche s'allume l'éteint sans explosion (règle PVE). |
| Un héros visé repousse un Pétard envoyé vers l'autre moitié pendant une Brèche | Il garde `owner_team` : il ne blesse toujours que l'équipe visée ; on ne renvoie pas un Pétard envoyé. |
| Un Pétard non crédité (aucun héros ne l'a touché depuis 2 s) explose près des deux équipes en invasion | Il blesse tout le monde, comme en PVE : c'est un monstre, pas un troll. |
| Deux héros adverses frappent la même cible dans le même tick | Le premier dans l'ordre des emplacements compte ; le second tombe dans les 12 ticks globaux et est ignoré (F-P3). |
| Deux attaquants dépasseraient 50 % des PV max de la cible en 1 s | Le coup qui dépasse est réduit à ce qui reste sous le plafond ; à 0, il ne compte pas mais l'attaquant ne perd pas sa recharge. |
| Un envahisseur est frappé par un monstre puis par un héros dans la même seconde | Les deux comptent : compteurs séparés (F-P3). |
| Coup doux (zone au sol) sur un héros dans ses i-frames | Ignoré, comme en PVE (étape 0 de Combat F1) ; il passe par F-P2 sinon. |
| Un coup tue malgré le plafond (victime sous 35 % de PV) | Normal : le plafond limite un coup, pas la mort. |
| Second souffle déclenché par un coup de monstre en PVP | Il compte comme son usage de la vie ; il ne se recharge que par une élimination de héros ou 120 s. |
| Un envahisseur est encore dans la moitié adverse 3 s après la fermeture de la Brèche | Il est renvoyé à son Fanal, sans dégâts ni mort ; ses offres et ses recharges sont conservées. |
| Un héros meurt en invasion | Il réapparaît chez lui ; sa gemme d'élimination tombe dans la moitié adverse (ramassable par l'adversaire seulement). |
| Envoi de troll alors que la moitié adverse est au plafond de 30 | L'envoi est refusé avant paiement, avec le message « Leur fonderie est pleine » : la Rancune n'est pas perdue. |
| Plus de 8 ennemis envoyés vivants | Le 9e envoi attend, refusé comme ci-dessus. |
| Un joueur quitte un 2v2 | Son équipe passe en 1v2 : `M(1)` pour ses vagues (moins d'ennemis), +50 % de Rancune (`leaver_rancune_bonus`), seuil de débordement inchangé, plus de confirmation pour les gros envois. Il peut revenir tant que la partie dure (Gestion R11). |
| Un allié lance un gros envoi que l'autre refuse | L'envoi est annulé sans coût ; on peut le relancer après la recharge de 10 s. |
| L'hôte quitte | Fin de partie propre pour tous, sans vainqueur (`technique.md`, décision 2 a). |
| Même héros dans les deux équipes | Autorisé. Les marques du Fantassin sont par héros (GDD) ; chaque Fantassin n'arrache que les siennes. |
| Deux joueurs de la même équipe choisissent le même héros | Refusé à l'écran de sélection (GDD Héros : une fois par équipe). |
| Offre ouverte pendant une invasion | Aucune protection, comme partout en multijoueur (GDD Objets). |
| Ultime lancé juste avant la fermeture de la Brèche | Il part normalement ; ses zones restent dans la moitié où il a été lancé. |
| Mutateur *Cadence Folle* (recharges −40 % pour tous) | Le plancher de P-Dash s'applique après le mutateur : il ne descend jamais sous 0,35 s. |
| Mutateur *Sang Chaud* (soin à chaque kill) | Soins soumis à P-Soins. |
| Mutateur *Double Boss* | Exclu du tirage en PVP. |
| Héros en garde (Brèche) frappé par deux adversaires | La garde réduit chaque coup ; P-Ténacité compte quand même les contrôles. |
| Égalité des PV de Fanal à 25 min, au point près | Match nul. |
| Le tireur d'un projectile meurt avant l'impact | Le projectile garde son équipe et son crédit (comme en PVE). |

## Dependencies

**En amont** (ce que ce document lit) :

| Système | Ce qu'il apporte | Sens |
|---|---|---|
| Réseau multijoueur (22) | hôte-joueur, compensation de latence, emplacements | Réseau → PVP |
| Gestion de partie (6) | modes, réapparition `T_pvp` (F4), mort subite, fin de partie | Partie ↔ PVP |
| Combat & dégâts (5) | résolution d'un dégât, équipes, tir ami, i-frames, recul | Combat ↔ PVP (la couche PVP s'insère dans F1) |
| Stats & modificateurs (4) | `StatBlock`, source `mode:pvp`, bornes | Stats → PVP |
| Héros & compétences (9) | kits, une fois par équipe, jauge d'ultime | Héros → PVP |
| Objets & raretés (8) | catalogue, Uniques, offres en réserve | Objets ↔ PVP (filtre et remplacements) |
| XP & niveaux (7) | courbe, gemme d'élimination | XP → PVP |
| Vagues & apparitions (11), IA ennemie (10) | vagues par moitié, Pétard, plafond d'ennemis | Vagues ↔ PVP (envois) |
| Arène procédurale (16) | arène en miroir, mur central, Brèches | Arène → PVP |
| Mutateurs (14) | même mutateur pour les deux équipes | Mutateurs → PVP |
| Multijoueur PVE (GDD coop) | réserve d'offres, forge par joueur, couleur de joueur, réapparition par héros | Coop → PVP (socle commun) |

**En aval** : Emotes & trolling (30) lit `troll_sent` ; Sessions & classement (32) lit le résultat par équipe ; Comeback
(17) lit l'état des Fanaux ; HUD (25) affiche Rancune, débordement et Brèches ; Feedback (24) et Sons (28) jouent
les envois et les éliminations.

**Réciprocité à ajouter** lors de la relecture (ce document ne modifie aucun autre fichier) : Combat (étape PVP dans F1,
question ouverte 1, formule de recul F5 à corriger, deux compteurs d'invulnérabilité), Stats (question ouverte 3 : réponse « oui, via `pvp.json` »), Héros (question ouverte 3 : 75 % de
jauge conservée), Gestion (R2 et mort subite du mode), IA ennemie (question ouverte 3 : crédit du Pétard = oui),
Mutateurs (question 4 : oui, sauf Double Boss), Arène (question 4 : miroir), `systems-index.md` (ligne 23 → ce
document).

## Tuning Knobs

Toutes dans `assets/data/pvp.json` (nouveau fichier, proposition). Aucune valeur de ce document ne reste en dur.

| Réglage | Valeur | Plage sûre | Ce qu'il change |
|---|---|---|---|
| `combat.i_frames_per_attacker` | 30 ticks | 24 – 36 | Rythme d'un duel (TTK ≈ (coups − 1) × valeur) |
| `combat.i_frames_global` | 12 ticks | 9 – 18 | Force du 2v1 |
| `combat.hero_burst_cap_per_s` | 0,5 | 0,4 – 0,7 | Temps minimum pour tuer à plusieurs (≥ 1 s à 0,5) |
| `combat.monster_iframes_separate` | true | — | Un coup de monstre ne protège pas des héros (F-P3) |
| `combat.hit_soft_share` (`s`) | 0,15 | 0,10 – 0,25 | À partir de quand un gros coup est amorti |
| `combat.hit_excess_ratio` (`β`) | 0,4 | 0,2 – 0,6 | Poids des builds au-dessus du seuil |
| `combat.hit_cap_share` (`c`) | 0,35 | 0,25 – 0,5 | Coups minimum pour tuer (1 / c) |
| `combat.armor_nonphysical_ratio` | 0,5 | 0 – 1 | Tankiness de Brèche contre Sévère |
| `combat.tenacity_window` / `tenacity_factor` / `tenacity_immune_from` | 3 s / 0,5 / 2 | 2 – 4 / 0,3 – 0,7 / 2 – 3 | Contrôles enchaînés (étourdissement et annulation) |
| `combat.interrupt_min_share` | 0,05 | 0 – 0,1 | Petit coup qui n'annule plus l'attaque |
| `combat.knockback_mult` / `knockback_max` | 0,6 / 17 | 0,4 – 1 / 14 – 20 | Distance de projection (4 m au plus avec 17) |
| `combat.dash_invuln_ticks` | 6 | 4 – 10 | Fenêtre d'esquive |
| `combat.dash_cooldown_floor_mult` / `_after_dash_s` / `_min_s` | 0,6 / 0,25 s / 0,35 s | 0,4 – 0,8 / 0,15 – 0,35 / 0,25 – 0,5 | Part du temps invulnérable (lu dans `_dash_cooldown_total`) |
| `combat.dash_strike_invulnerable` | false | — | Attaque en dash invulnérable ou non |
| `combat.ult_invuln_max` / `ult_telegraph_min` | 0,3 / 0,4 s | 0,2 – 0,5 / 0,3 – 0,6 | Lisibilité des ultimes |
| `combat.ult_gain_per_hp_share` | 5 % | 3 – 8 % | Ultimes par combat |
| `combat.ult_monster_gain_mult` | 0,5 | 0,25 – 1 | Ultimes prêts à chaque Brèche |
| `combat.ult_keep_on_death` | 0,75 | 0,5 – 1 | Retour en jeu avec ultime |
| `combat.heal_wound_mult` / `heal_wound_time` | 0,6 / 4 s | 0,4 – 0,8 / 3 – 6 | Poids des soins |
| `combat.last_breath_per_life` / `last_breath_recharge_s` / `last_breath_invuln_s` | 1 / 120 / 0,75 | — / 90 – 180 / 0,5 – 1,5 | Second souffle |
| `combat.spawn_invuln_breaks_on_attack` / `spawn_invuln_s` | true / 2 s | — / 1 – 3 | Réapparition |
| `combat.rust_mark_duration_on_hero` | 3 s | 2 – 4 | Marques du Fantassin sur un héros |
| `stat_overrides.crescent_count_add.max` / `shard_count_add.max` / `ember_count_add.max` | 6 / 10 / 4 | 4 – 10 | Projectiles à l'écran |
| `items.vampirisme_rouille.max_stacks` | 3 | 2 – 5 | Soins par kill |
| `items.finisher_explosif.max_stacks` / `items.gant_surcharge.max_stacks` | 2 / 2 | 1 – 3 | Effets empilables |
| `items.coeur_reacteur_maudit.stats.damage_mult_x` | 1,25 | 1,1 – 1,5 | Seul objet commun multiplicatif |
| `uniques.max_per_match` / `budget` / `primary_layer` / `effect_max_points` | 1 / 6 / `add` / 2 | 1 – 2 / 5 – 7 / — / 1 – 3 | Variance des Uniques |
| `offers.sources` | `["level"]` | — | Sources d'offres (Failles, Autels, boss exclus) |
| `modes.debordement.waves.wave_duration` / `break_time` | 65 s / 6 s | 50 – 80 / 4 – 10 | Pression de base (vague 17 à 20 min) |
| `modes.debordement.max_alive_per_half` | 30 | 24 – 30 | Budget de performance (ADR-0012 : 60 au total) |
| `modes.debordement.overflow_threshold` | 18 | 12 – 24 | Marge avant de saigner |
| `modes.debordement.overflow_dps_per_enemy` | 0,4 | 0,2 – 0,6 | Vitesse de la défaite par débordement |
| `modes.debordement.overflow_cap_per_min` | 0,15 | 0,10 – 0,20 | Anti-boule de neige |
| `modes.debordement.drill_health` / `drill_armor` | 1 200 / 40 | 800 – 2 000 | Durée de partie |
| `modes.debordement.hero_drill_hit` / `hits_per_s` / `defended_mult` / `defense_radius` | 1 PV / 3 / 0,5 / 8 m | 0,5 – 2 / 2 – 4 / 0,3 – 0,7 / 6 – 12 | Poids des invasions, avantage au défenseur |
| `modes.debordement.breach_first` / `breach_every` / `breach_every_sudden` | 2:30 / 3 min / 2 min | — / 2 – 4 / 1 – 3 | Moments de PVP direct |
| `modes.debordement.breach_open_s` / `breach_warn_s` / `breach_return_s` | 45 / 10 / 3 | 30 – 60 / 5 – 15 / 2 – 5 | Fenêtre d'invasion |
| `modes.debordement.sudden_death_min` / `end_min` | 20 / 25 | 15 – 25 / 20 – 30 | Durée de partie |
| `modes.debordement.sudden_overflow_mult` / `sudden_respawn_mult` | 2 / 1,5 | 1,5 – 3 / 1 – 2 | Fin de partie forcée |
| `modes.debordement.rancune_elite_mult` / `rancune_fast_elite_mult` / `fast_elite_s` | 8 / 1,5 / 10 s | 4 – 10 / 1 – 2 / 5 – 15 | Récompense des Élites |
| `modes.debordement.rancune_clear_bonus` | 0,5 | 0 – 1 | Récompense de la vitesse de nettoyage |
| `modes.debordement.troll_costs` | Meute 20, Barrage 25, Mur 30, Pétards 30, Champion 80, Malédiction 40, Cadeau 15 | ×0,5 – ×2 | Fréquence du trolling |
| `modes.debordement.troll_confirm_above` / `troll_confirm_s` | 30 / 5 s | 20 – 50 / 3 – 8 | Anti-sabotage de la Rancune commune |
| `modes.debordement.troll_cooldown_s` / `max_sent_alive` / `portal_warn_s` | 10 / 8 / 2 s | 5 – 20 / 4 – 12 / 1 – 3 | Spam de trolling, lisibilité |
| `modes.debordement.curse_fog_s` / `curse_heavy_s` / `curse_heavy_mult` | 15 / 12 / 0,8 | 8 – 20 / 8 – 15 / 0,7 – 0,9 | Malédictions |
| `modes.debordement.gift_gold_chance` / `gift_gold_per_level` / `gift_petards` / `gift_fuse_s` | 0,6 / 10 / 3 / 20 s | 0,4 – 0,8 / 5 – 20 / 2 – 4 / 10 – 30 | Cadeau empoisonné |
| `modes.debordement.leaver_rancune_bonus` | 0,5 | 0,25 – 1 | Équipe réduite après un départ |
| `modes.debordement.comeback_rancune_bonus` / `_below` | 0,2 / 0,4 | 0 – 0,4 / 0,3 – 0,5 | Retour en jeu |
| `emotes.min_interval_s` / `max_per_30s` | 3 / 5 | 2 – 5 / 3 – 8 | Spam d'emotes |

### Réglages du lot 2 (2026-12-16, par simulation)

Valeurs en vigueur dans `assets/data/pvp.json > modes.debordement` ; elles remplacent celles du tableau ci-dessus et des
exemples de D2, F-P9, F-P10 et F-P13. Étude, tableau avant / après et limites du modèle :
`tools/balance/pvp/RESULTATS.md`. ⚠ Modèle, pas mesure en jeu : à valider au premier essai.

| Réglage (`pvp.json`) | Avant | Après | Plage sûre | Raison |
|---|---|---|---|---|
| `end.sudden_death_s` | 1200 (20:00) | 900 (15:00) | 840 – 1200 | Équipes égales : aucun Fanal ne tombait avant 20 min ; la mort subite ouvre la fenêtre visée de 15 à 20 min |
| `end.timeout_s` | 1500 (25:00) | 1200 (20:00) | 1200 – 1500 | Partie finie à 20 min au plus |
| `fanal.sudden_threshold_drop_per_min` | absent | 3 | 2 – 6 | **Règle nouvelle (F-P9)** : en mort subite le seuil baisse de cette valeur par minute, jusqu'au plancher |
| `fanal.sudden_threshold_floor` | absent | 12 | 10 – 14 | **Plancher du seuil** : une moitié tenue sous 12 monstres ne déborde jamais, l'avance acquise compte |
| `fanal.sudden_cap_per_min` | absent | 0,35 | 0,30 – 0,45 | **Plafond de perte en mort subite** (7 PV/s) : une mort seule coûte au plus 14 % d'un Fanal |
| `fanal.sudden_drain_per_min` | absent | 0,25 | 0,10 – 0,30 | **Règle nouvelle, à valider (F-P9)** : usure commune des deux Fanaux en mort subite ; sans elle 80 à 97 % des parties égales finissent au chronomètre |
| `end.draw_window_s` | absent | 1,0 | 0,5 – 2 | **Règle nouvelle (D2 R6)** : match nul seulement si les deux Fanaux tombent à moins de cette durée d'écart |
| `fanal.sudden_death_mult` | 2 | 2 | 2 – 3 | Inchangé : à ×4 sans plafond (premier essai du lot 2) une moitié pleine perdait le Fanal en 17 s |
| `fanal.overflow_threshold` | 18 | 22 | 18 – 24 | Moins de chutes avant 15 min entre équipes faibles égales : à 22 elles tiennent jusqu'à la mort subite dans 65 % des parties |
| `fanal.overflow_per_enemy_s` | 0,4 | 0,6 | 0,4 – 0,6 | Vitesse de la chute en mort subite (avant, le plafond par minute la borne) |
| `fanal.overflow_cap_per_min` | 0,15 | 0,20 | 0,12 – 0,20 | Forte contre faible : fin vers 13:00 au lieu de 15:49 |
| `fanal.hero_hit_loss` | 1 | 1 | 1 – 1,5 | Inchangé : à 2, « ignorer le boss et frapper le Fanal à deux » gagnait 67 à 87 % contre toute autre stratégie |
| `max_sent_alive` | 12 | 20 | 12 – 24 | 12 était sous le seuil de débordement : les envois seuls ne faisaient jamais déborder |
| `troll_max_per_60s` / `troll_cooldown_s` | 5 / 10 s | 8 / 7 s | 5 – 8 / 7 – 10 | Les équipes rapides étaient limitées par le nombre d'envois, pas par leur Rancune |
| `boss_hp_per_h` | 1750 | 1750 | 1600 – 2000 | Inchangé : boss commun tué en 26 à 29 s par deux héros moyens, trajet compris (cible 25 à 30 s) |
| `centre_boss.partial_rancune_mult` | absent | 0,6 | 0,3 – 0,8 | **Règle nouvelle (D2 R8)** : boss retiré sans être tué → chaque équipe touche Rancune du boss × 0,6 × part des PV qu'elle a retirés ; ni réparation ni offre |
| `breaches.respawn_mult` | absent | 0,5 | 0,3 – 0,8 | **Règle nouvelle (F-P13)** : délai de réapparition ×0,5 tant qu'une Brèche est ouverte (16 à 24 s mangeaient la moitié d'une Brèche de 45 s) |

Autres règles du lot 2 (sans réglage) : un envoi est refusé, Rancune gardée, si la moitié adverse n'a plus assez de
places sous son plafond de vivants (CA-P17, motif « leur moitié est pleine ») ; un cadeau empoisonné ouvert alors que
ses Pétards ne tiendraient pas explose sur qui l'ouvre (l'envoyeur n'a pas payé pour rien) ; les monstres retenus par le
plafond restent dus **une vague au plus** et sortent avec les PV de leur vague d'origine (D2 R2).

## Acceptance Criteria

Tests dans `tests/unit/pvp/` (Logique) et `tests/integration/pvp/` (Intégration). Les valeurs viennent de `pvp.json`.

| # | Règle | Critère (Étant donné / Quand / Alors) | Type |
|---|---|---|---|
| CA-P01 | Équipes | **Étant donné** deux héros d'équipes différentes, **quand** l'un frappe l'autre, **alors** des dégâts sont infligés ; entre deux héros de la même équipe, aucun dégât, recul ni étourdissement, zones comprises. | Logique |
| CA-P02 | F-P1 | **Étant donné** une victime à 124 d'armure, **quand** elle prend 100 de feu en PVP, **alors** elle perd 62 ; en PVE, 100. | Logique |
| CA-P03 | F-P2 | **Étant donné** un Fantassin à 511 PV, **quand** il prend 245 dégâts après armure d'un héros, **alors** il perd 144 ; 1 000 dégâts → 179 (plafond 35 %). | Logique |
| CA-P04 | F-P3 | **Étant donné** un 2v1, **quand** A frappe à t = 0 et B à t = 0,2 s, **alors** les deux coups comptent ; B à 0,1 s est ignoré ; A à 0,3 s est ignoré, à 0,5 s il compte. | Logique |
| CA-P05 | F-P3 | **Étant donné** une victime à 300 PV qui a perdu 140 PV face aux héros depuis 0,8 s, **quand** un coup de 60 arrive, **alors** elle perd 10 (plafond de 150 en 1 s). | Logique |
| CA-P06 | F-P3 | **Étant donné** un envahisseur frappé par un monstre, **quand** un héros adverse le frappe 0,1 s plus tard, **alors** le coup du héros compte ; et inversement. | Logique |
| CA-P07 | F-P4 | **Étant donné** 3 coups en 1,2 s, **quand** on lit l'étourdissement, **alors** 15, 8 puis 0 tick, et le 3e coup n'annule pas l'attaque ; un coup de 2,7 % des PV max n'annule jamais l'attaque. | Logique |
| CA-P08 | F-P5 | **Étant donné** la Citadelle de Brèche (K 36) sur Demain-9, **quand** elle touche en PVP sur sol plat, **alors** le recul parcourt 4,0 m ± 0,2 (14,5 m ± 0,5 en PVE). | Intégration |
| CA-P09 | F-P6 | **Étant donné** Demain-9 avec `dash_cooldown_mult` à 0,3, **quand** elle enchaîne ses dashs pendant 10 s en PVP, **alors** elle est invulnérable au plus 24 % du temps, et jamais pendant une attaque en dash. | Intégration |
| CA-P10 | F-P7 | **Étant donné** Sévère qui lance la Couronne, **quand** un adversaire la frappe 0,5 s après le début, **alors** le coup compte ; à 0,2 s, il est ignoré. | Intégration |
| CA-P11 | F-P8 | **Étant donné** une Cape du Dernier Souffle, **quand** un 2e coup mortel arrive dans la même vie en PVP, **alors** le héros meurt ; le Second souffle revient après une élimination de héros ou 120 s. | Logique |
| CA-P12 | K13 | **Étant donné** un Pétard **de vague** repoussé par A au milieu des alliés de A et de deux adversaires, **quand** il explose, **alors** seuls les adversaires (et les monstres) prennent des dégâts. | Intégration |
| CA-P13 | K13, D5 | **Étant donné** une Pluie de Pétards envoyée par l'équipe 1, **quand** un héros de l'équipe 2 tue un Pétard pendant sa mèche, **alors** l'explosion blesse l'équipe 2 et pas l'équipe 1 ; tué avant la mèche, il disparaît sans exploser. | Intégration |
| CA-P14 | F-P9 | **Étant donné** 24 ennemis vivants dans une moitié, **quand** 60 s passent hors mort subite, **alors** le Fanal perd 72 PV ; avec 30 ennemis, 240 PV (plafond de 20 %). | Logique |
| CA-P15 | F-P10 | **Étant donné** deux envahisseurs qui frappent le Fanal pendant 45 s, **quand** aucun défenseur n'est à moins de 8 m, **alors** il perd 270 PV ; avec un défenseur, 135 PV. | Logique |
| CA-P16 | F-P11 | **Étant donné** la vague 15, **quand** une équipe envoie une Meute, **alors** elle paie 57 Rancune, 4 Faucheurs apparaissent chez l'adversaire après 2 s de portail, et leur mort ne rapporte pas de Rancune ; une vague vidée avant la suivante rapporte +50 %. | Intégration |
| CA-P17 | D5 | **Étant donné** une moitié adverse à 30 ennemis, **quand** on tente un envoi, **alors** il est refusé et la Rancune reste ; **étant donné** une équipe de 2, **quand** un joueur choisit un envoi de plus de 30, **alors** il ne part qu'après la confirmation de son allié. | Logique |
| CA-P18 | D2 R2 | **Étant donné** une même graine, **quand** les deux moitiés jouent les vagues 1 à 10, **alors** elles reçoivent les mêmes compositions, Élites et affixes, aux mêmes ticks, hors envois. | Logique |
| CA-P19 | D2 R2 | **Étant donné** le modèle d'équilibrage, **quand** une équipe de 2 en build PVP-niveaux joue la vague de 15 min (sans envoi), **alors** elle la vide en moins de 40 s. | Logique (`tests/balance/`) |
| CA-P20 | A1 | **Étant donné** le modèle d'équilibrage mis à jour, **quand** on calcule les duels entre héros fragiles de 5 à 25 min, **alors** ils durent 1,5 à 4 s dans les trois builds, et à deux contre un, jamais moins de 1,0 s. | Logique (`tests/balance/`) |
| CA-P21 | D6 | **Étant donné** une capture depuis la caméra de jeu en 2v2 pendant une Brèche, **quand** on la compare aux couleurs réservées, **alors** chaque adversaire porte un losange et un contour rose, aucun effet d'équipe n'utilise une couleur réservée en grande surface, aucun portail d'envoi n'est violet, et les télégraphes ennemis restent visibles. Même vérification sur deux copies filtrées (protanopie, deutéranopie) : losanges et anneaux restent distincts. Captures retenues dans `production/qa/evidence/`. | Visuel (bloquant) |

## Recommandations classées

1. **Finir la coop d'abord** (ordre validé). Tout ce qui est commun (réserve d'offres, forge par joueur, réapparition,
   couleurs de joueur) se code une seule fois.
2. **Corriger le dash enchaînable, en PVE aussi** : au plancher ×0,3, Demain-9 est invulnérable 91 % du temps (un tick
   vulnérable sur onze), le Fantassin 69 % (K1). Le code empêche déjà de relancer un dash pendant un dash : il faut un
   **plancher de recharge** égal à la durée du dash + 0,25 s, lu dans `_dash_cooldown_total` (Demain-9 : 40 %, F-P6).
   *1 nuit, avec un test.*
3. **Socle PVP** : équipes génériques au lieu de `"hero"` / `"enemy"`, `pvp.json`, règles D3 (F-P1 à F-P8), deux
   compteurs d'invulnérabilité (monstres / héros), appeler `pvp_respawn_seconds`. *4 à 5 nuits.* Les règles se testent
   sans réseau, sur deux héros en local.
4. **Banc d'essai « Manches courtes » en 1v1 local** pour régler D3 au ressenti avant le mode final. *3 à 4 nuits.*
   Mesurer le temps pour tuer réel et le comparer à A1.
5. **Mode Débordement en 2v2 entre amis** (D2, D5). *8 à 9 nuits* (détail en D1). Commencer par la Brèche, le Fanal,
   trois envois (Meute, Pétards envoyés, Malédiction) et le bonus de vitesse, puis le reste. Simuler d'abord le
   débordement (CA-P19) avec les scripts de `tools/balance/multijoueur/`.
6. **Uniques en PVP** : 1 par partie, budget 6, couche additive (option A). Le « 1 par partie » sert aussi le PVE
   (GDD coop, recommandation 3).
7. **Lisibilité** : losange adverse d'abord, rose ensuite ; rose retiré des couleurs de joueur en PVP ; portails
   d'envoi hors du violet ; télégraphe ≥ 0,4 s des gros coups ; trancher la traînée bleue du Fantassin.
8. **Corriger Combat F5** (recul) : la formule `v² / 60` surestime les distances (21,6 m au lieu de 14,5 m pour K 36).
9. **Armure contre tous les types** : la question vaut aussi en PVE (constat ⚠ du GDD coop A3). La décider une fois.
10. **Siège** seulement avec un public plus large, du matchmaking et un serveur dédié (classé, système 32).

## Open Questions

**Q1. Quel mode pour commencer le 2v2 entre amis ?** — **Tranché par Juan David le 2026-11-21 : A, Débordement.**
- **A. Débordement** (recommandé) : PVE en parallèle, Rancune (plus pour l'équipe rapide), envois, Brèches toutes les
  3 min dès 2:30. Le Fanal adverse se détruit par les invasions et par le débordement, ce qui répond à Gestion R2
  (« objectifs ennemis à détruire »). Pour le joueur : le build PVE reste le cœur, le trolling est la boucle, les duels
  sont courts et choisis. *5 + 8 à 9 nuits.*
- B. Manches courtes : duels purs, build entre deux manches. Pour le joueur : nerveux, mais tout le jeu repose sur un
  équilibre héros contre héros encore fragile. *5 + 3 à 4 nuits.*
- C. Siège avec sbires : une autre lecture de Gestion R2, façon MOBA (les vagues deviennent des sbires qui marchent vers
  les objectifs adverses). Pour le joueur : le plus « grand », mais creux à 2v2. *5 + 14 à 20 nuits.*
- D. Roi de la colline. Pour le joueur : chaotique, favorise Brèche et Sévère. *5 + 5 à 6 nuits.*

**Q2. Quel rythme pour un combat entre deux héros ?**
- **A. Coup amorti + invulnérabilité par attaquant + plafond de 50 % des PV par seconde** (recommandé) : duel en 1,5 à
  4 s à tout moment de la partie, 1,2 à 2,5 s à deux contre un, jamais moins de 1 s. Pour le joueur : le temps de voir,
  d'esquiver et de répondre ; le jeu d'équipe paie. *Compris dans le socle (2 nuits sur les 4 à 5).*
- B. Plafond dur de 25 % par coup, invulnérabilités actuelles : 4 coups toujours, simple à lire, mais les builds ne
  comptent presque plus en fin de partie et le 2 contre 1 ne paie pas. *1 nuit.*
- C. Garder le code tel quel : 0,6 à 3 s, « premier qui touche gagne », le 2 contre 1 ne paie pas. *0 nuit.*

**Q3. Que faire des objets puissants et des Uniques en PVP ?**
- **A. Même catalogue + couche `pvp.json`** (recommandé) : quelques objets bornés ou modifiés, Unique à budget 6 en couche
  additive, ni Faille ni Autel. Pour le joueur : il retrouve ses objets, sans les parties « gagnées au tirage ».
  *1 à 2 nuits.*
- B. Liste d'objets propre au PVP : contrôle total, mais deux catalogues à maintenir et à apprendre. *3 à 4 nuits.*
- C. Uniques bannis en PVP : très sûr, mais on retire l'un des crochets du jeu. *0,5 nuit.*
- D. Tout identique au PVE : aucune variance contrôlée. *0 nuit.*

**Q4. Quel trolling contre l'équipe adverse ?**
- **A. Rancune et envois** (recommandé) : meutes, Pétards envoyés (qui ne se retournent pas), Élite au choix,
  malédictions, cadeau empoisonné, emotes ; gros envois confirmés par un allié. Pour le joueur : on agit sur l'autre
  équipe même sans la croiser, et un allié ne peut pas gaspiller la réserve commune. *Compris dans le mode (≈ 3 des 8 à
  9 nuits).*
- B. Seulement le Pétard renvoyé et les emotes : moins cher, mais le trolling reste anecdotique. *1 nuit.*
- C. Invasions seulement : du PVP direct, aucun envoi. *2 nuits.*

**Q5. Comment reconnaître les équipes ?**
- **A. Relative, forme d'abord** (recommandé) : alliés en blanc froid avec un anneau, adversaires avec un losange et un
  contour rose ; rose retiré des couleurs de joueur en PVP. Pour le joueur : aucune réflexion, et ça marche pour les
  daltoniens. *1 nuit (contours, losanges, captures filtrées).*
- B. Couleurs absolues (Équipe Ivoire, Équipe Rose) : plus facile à commenter, mais il faut se rappeler de son camp.
  *1 nuit.*
- C. Formes seulement : aucune couleur prise, trop faible dans la mêlée. *0,5 nuit.*

**Q6. Faut-il borner l'enchaînement des dashs en PVE aussi ?** — **Tranché par Juan David le 2026-11-21 : A, partout** (appliqué le même jour : `hero_controller.json > dash > cooldown_min_extra_seconds` = 0,25 s, données v22).
- **A. Oui : plancher de recharge = durée du dash + 0,25 s pour tous les héros** (recommandé). Demain-9 au plancher passe
  de 91 % à 40 % du temps invulnérable, le Fantassin de 69 % à 38 % ; un dash normal (recharge au-dessus du plancher)
  ne change pas. Pour le joueur : le dash reste une esquive, plus un bouclier permanent que les boss ne peuvent pas
  percer. *1 nuit, avec un test.*
- B. Oui : 6 ticks invulnérables pour tous les dashs, en PVE aussi. Plus fort, mais change la sensation du dash de tous
  les héros, même sans objet. *1 nuit, plus des essais de ressenti.*
- C. Seulement en PVP (P-Dash) : le PVE garde l'abus. *Compris dans le socle.*

**Questions plus petites, à trancher plus tard** : symétrie miroir ou rotation à 180° (Arène, question 4) ; durée de la
mort subite et dépassement du plafond de 30 s de réapparition (F-P13) ; nom du Fanal et de la Rancune (équipe
Narratif) ; incohérence de numérotation dans `systems-index.md` (le tableau d'ordre de conception numérote « 30 Objectifs
PVP, 31 Emotes », la liste des systèmes « 23 Objectifs PVP, 30 Emotes » : ce document suit la liste des systèmes).
