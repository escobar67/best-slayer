---
status: designed
source: (aucun code — système nouveau)
date: 2026-11-08
verified-by: Juan David
---

# Boss scriptés

> **Status**: Approved
> **Author**: Juan David + Claude (mode lean — décisions par défaut, à valider en Questions ouvertes)
> **Last Updated**: 2026-11-08
> **Last Verified**: 2026-11-08
> **Implements Pillar**: Pilier 4 — Le skill décide ; Pilier 2 — Le hasard au service du joueur (patterns changeants)

## Summary

Trois boss par partie d'Arène : un **boss de mi-parcours à 10:00**, un autre à **20:00** (tirés parmi 2 pour le biome 1,
jamais le même deux fois) et le **boss final** après la vague 20. Chaque boss a 2 ou 3 **phases** selon ses PV, un jeu
d'attaques **toujours télégraphiées** (au moins 0,5 s) tirées au hasard à graine, et une **jauge de déséquilibre** qui
récompense la maîtrise : la remplir (finishers, renvois, coups dans le dos) étourdit le boss 3 s. Vaincre le boss final =
victoire.

## Overview

Un boss réutilise le squelette de l'IA ennemie (états, phases d'attaque de Combat, ciblage par menace, autorité serveur),
avec en plus : barre de vie en haut de l'écran, phases, sélection d'attaques par poids et recharges, déséquilibre, et
arrêt des vagues pendant le combat (Vagues & apparitions R11). Données : `assets/data/bosses/<id>.json`.

## Player Fantasy

« Un duel que je finis par lire. » Au premier essai, le Contremaître surprend ; au troisième, le joueur saute par-dessus
l'onde de choc, contourne la charge, renvoie l'orbe géant de la Mère-Crachat dans sa figure et la met à genoux. La fin de
partie est un vrai combat de fin, pas une vague de plus.

## Detailed Design

### Core Rules

1. **Calendrier** (Gestion de partie F1) : boss A à 10:00, boss B à 20:00, boss final après la vague 20 (au plus tard
   27:00). A et B sont tirés dans le flux `boss` parmi les boss de mi-parcours du biome, **sans répétition** ; B est la
   version « renforcée » (PV et dégâts de son créneau, F1).
2. **Entrée en scène** : bannière avec nom et sous-titre sarcastique, 2 s pendant lesquelles le boss apparaît (invulnérable,
   n'attaque pas). Les ennemis encore présents restent.
3. **Télégraphes** : toute attaque de boss a une préparation visible d'au moins **0,5 s** (30 ticks), avec forme au sol
   quand elle touche une zone. Aucune attaque instantanée.
4. **Sélection des attaques** : à chaque fin de récupération, tirage pondéré (flux `boss`) parmi les attaques **prêtes**
   de la phase courante (recharge écoulée, condition de distance remplie) ; jamais la même attaque **3 fois de suite**.
5. **Phases** par seuils de PV (ex. 50 % pour les mi-parcours ; 66 % et 33 % pour le final). Au changement : 1,5 s
   d'invulnérabilité, cri, onde qui repousse les héros (sans dégâts), nouvelle liste d'attaques, rythme plus rapide.
6. **Jamais interrompu** par le recul (comme les Élites). À la place, **déséquilibre** (F2) : jauge de 0 à 100 ; pleine →
   *Étourdi* 3 s, dégâts reçus +25 %, puis jauge à 0. La jauge baisse de 5 par seconde hors attaque.
7. **Ciblage** : menace de l'IA ennemie (F1) ; certaines attaques visent le héros le plus éloigné (précisé par attaque).
8. **Rage** (Gestion de partie F7) : à partir de 30:00, dégâts du boss ×(1 + 0,1 par minute), plafond ×2.
9. **Récompenses** : XP du boss (XP & niveaux : 40·`v`) ; boss de mi-parcours → **une offre d'objets garantie** de rareté
   au moins **épique** (une par héros) ; boss final → victoire (Gestion de partie).
10. **Coop** : PV ×(1 + 0,75 × (N − 1)) ; déséquilibre requis ×(1 + 0,5 × (N − 1)).
11. **Hasard à graine** : choix des boss, tirages d'attaques et variantes dans `boss`. Même graine + mêmes actions →
    même combat.

### Les boss du biome 1 (MVP)

**Le Contremaître** (mi-parcours, corps à corps) — un chef de chantier rouillé, énorme marteau.
| Attaque | Télégraphe | Effet | Contre |
|---|---|---|---|
| Charge sur rail | Ligne rouge au sol 0,8 s | Fonce en ligne droite (16 m/s), 30 phys., gros recul ; s'étourdit 1 s s'il heurte un mur | Pas de côté ; l'attirer vers un mur |
| Coup de marteau | Lève le marteau 0,7 s | Onde de choc en anneau qui s'étend (rayon 2 → 10 m, hauteur 0,5 m), 25 phys. | **Sauter** par-dessus l'anneau ou dasher au travers |
| Appel au turbin | Siffle 0,6 s | Fait venir 4 Faucheurs (6 en phase 2) avec cercles d'apparition | Les nettoyer au combo, marquer pour la lame |
| *Phase 2 (≤ 50 %)* | — | Double onde (2 anneaux espacés de 0,5 s), charge suivie d'un coup de marteau | Rythme saut-saut |

**La Mère-Crachat** (mi-parcours, distance) — une cuve vivante qui crache de la faille.
| Attaque | Télégraphe | Effet | Contre |
|---|---|---|---|
| Pluie d'orbes | 6 cercles verts au sol 0,9 s | Orbes tombent dans les cercles, 20 faille | Sortir des cercles |
| Orbe géant | Gonfle 1,0 s | Orbe lent (7 m/s), 40 faille ; **renvoyable** : il faut le frapper 3 fois (combo ou lame) | Le renvoyer → 150 dégâts au boss + 35 de déséquilibre |
| Spirale | Tourne sur elle-même 0,6 s | Spirale d'orbes avec des trous réguliers, 12 faille chacun | Dasher à travers les trous |
| *Phase 2 (≤ 50 %)* | — | Pluie de 10 cercles, 2 orbes géants à la suite, se déplace entre 3 positions | Choisir lequel renvoyer |

**Le Grand Recycleur** (final, 3 phases) — machine-broyeuse qui recrache des morceaux de l'arène.
| Phase | Attaques principales | Particularité |
|---|---|---|
| 1 (100 – 66 %) | Balayage de bras (arc 180°, 0,8 s) ; Mâchoire (morsure frontale, 0,6 s) ; Rejet (3 Pétards) | Fenêtre de dos exposé 1,5 s après le balayage |
| 2 (66 – 33 %) | + Tapis roulants (bandes au sol marquées 1 s qui poussent vers lui) ; Laser de tri (ligne qui tourne lentement, 0,8 s) | L'arène se rétrécit d'un anneau de broyeurs au bord |
| 3 (33 – 0 %) | Combinaisons des phases 1 et 2, récupérations plus courtes ; « Grand broyage » (aspiration 2 s puis onde, à sauter) | Ennemis normaux réapparaissent par 2 toutes les 10 s |

### States and Transitions

| État | Entrée | Sortie |
|---|---|---|
| *Entrée* | heure du boss | 2 s → *Choix* |
| *Choix* | fin de récupération | attaque tirée → *Préparation* |
| *Préparation* / *Active* / *Récupération* | phases de Combat | → *Choix* |
| *Changement de phase* | seuil de PV franchi | 1,5 s → *Choix* (nouvelle liste) |
| *Étourdi* | déséquilibre à 100 | 3 s → *Choix* |
| *Mort* | PV ≤ 0 | mi-parcours : récompense + reprise des vagues ; final : `match_won` |

### Interactions with Other Systems

| Système | Ce qui passe | Sens |
|---|---|---|
| Gestion de partie (6) | Heures des boss, rage, victoire à la mort du boss final | ↔ |
| Vagues & apparitions (11) | Arrêt et reprise des vagues ; invocations du boss passent par le placement d'apparition | ↔ |
| IA ennemie (10) | Squelette d'états, ciblage par menace, autorité serveur | IA → Boss |
| Combat & dégâts (5) | Phases d'attaque, zones, dégâts typés, renvoi | ↔ |
| Hasard à graine (2) | Flux `boss` | Hasard → Boss |
| XP (7), Objets (8) | XP du boss ; offre épique garantie | Boss → XP / Objets |
| HUD (25), Feedback (24), Sons (28) | Barre de boss, déséquilibre, bannières, musique de boss | Boss → Présentation |

## Formulas

**F1 — PV et dégâts par créneau** (solo, avant coop) :
| Créneau | PV | Multiplicateur de dégâts | Durée visée |
|---|---|---|---|
| 10:00 | 7 800 | ×1,0 | 60 – 90 s |
| 20:00 | 22 000 | ×1,4 | 60 – 90 s |
| Final | 60 000 | ×1,6 | 120 – 180 s |
Calibrage (2026-11-08, `tests/balance/boss_ttk_test.gd`) : DPS brut simulé d'un build moyen (niveau + objets tirés avec les poids de rareté) ≈ 105 à 10 min, 200 à 20 min, 250 à 25 min, temps effectif de frappe 60 % → durées de 79 s / 78 s / 160 s. **Recalibré le 2026-11-09** après la migration du catalogue d'objets (F5 du GDD Objets : Frénésie +25 %, Œil du Chasseur, Cœur de Réacteur ×1,5) : DPS brut ≈ 137 / 333 / 459, PV 7 800 / 18 500 / 51 000 → 75 s / 74 s / 151 s. L'hypothèse initiale (160 / 260 / 320) était trop optimiste pour les données actuelles. **Recalibré le 2026-11-15** (affinités par héros, transformations de build et rééquilibrage des objets, GDD Objets R13-R15 ; le modèle compte désormais les stats des transformations) : DPS brut ≈ 199 / 562 / 748, PV 7 800 / 22 000 / 60 000 → 65 s / 65 s / 134 s. À confirmer en test de jeu.

**F2 — Déséquilibre** : gains par coup qui touche : coup normal +1, finisher +8, lame boomerang +3 (+6 si elle touche le
**dos**, angle > 120° avec l'avant du boss), projectile renvoyé +25, interruption impossible. Seuil `100 × (1 + 0,5 (N − 1))`.
Baisse : −5 par seconde hors *Étourdi*. Étourdi : 3 s, dégâts reçus ×1,25.
*Exemple* : solo, 2 orbes géants renvoyés (70) + 4 finishers (32) = 102 → étourdi.

**F3 — Sélection** : poids de chaque attaque dans les données ; une attaque utilisée voit son poids × 0,5 pour le tirage
suivant ; interdiction de 3 répétitions de suite ; si aucune attaque n'est prête, le boss se repositionne 0,5 s.

**F4 — Coop** : `PV = PV_créneau × (1 + 0,75 × (N − 1))` → N = 2 : ×1,75 ; N = 4 : ×3,25.

## Edge Cases

- **Boss qui arrive alors que les héros sont tous morts / en réapparition** : l'entrée est retardée jusqu'au retour d'un héros.
- **Boss de 10:00 pas encore mort à 20:00** : le boss de 20:00 attend la mort du premier ; l'horloge des vagues est gelée
  pendant tout combat de boss, l'horloge de partie (rage, plafond de 40:00) continue.
- **Boss poussé contre un mur pendant la charge** : il s'étourdit 1 s (voulu).
- **Seuil de phase franchi pendant l'Étourdi** : l'étourdissement se termine d'abord, puis le changement de phase.
- **Dégâts qui feraient sauter une phase** (gros coup) : les PV s'arrêtent au seuil, le reste est perdu (pas de saut de phase).
- **Héros qui se cache derrière un obstacle** : les attaques à distance du boss visent le point visible le plus proche ;
  les invocations le trouvent.
- **Écarts avec le code actuel** : aucun boss.

## Dependencies

**Amont (GDD écrits)** : IA ennemie (10), Combat & dégâts (5), Gestion de partie (6), Vagues & apparitions (11),
Hasard à graine (2), XP (7), Objets (8).
**Aval** : Boss adaptatifs (13, VS), HUD (25), Feedback (24), Sons (28).

**Interface proposée (provisoire, à figer par ADR)** : `BossBase` (hérite du squelette d'`EnemyBase`) avec `phases: Array[BossPhase]`,
`BossAttack` (ressource : poids, recharge, distance, télégraphe, zones) ; signaux `boss_spawned(id)`, `phase_changed(i)`,
`stagger_changed(value)`, `staggered`, `boss_died(id)`.

## Tuning Knobs

| Réglage | Valeur | Plage sûre | Effet |
|---|---|---|---|
| PV par créneau | 7 800 / 22 000 / 60 000 | ±30 % | Durée des combats |
| Dégâts par créneau | ×1,0 / 1,4 / 1,6 | — | Menace |
| Télégraphe minimal | 0,5 s | 0,4 – 0,8 | Lisibilité |
| Seuils de phase | 50 % ; 66 / 33 % | — | Rythme du combat |
| Déséquilibre : seuil / baisse / durée / bonus | 100 / 5 par s / 3 s / +25 % | — | Récompense de maîtrise |
| Coop : PV / déséquilibre par joueur en plus | +75 % / +50 % | — | Difficulté en groupe |
| Rareté minimale de l'offre de boss | épique | rare – légendaire | Moment fort du build |

## Visual/Audio Requirements

- Silhouettes immenses et lisibles (×3 – ×5 la taille d'un héros) ; télégraphes de couleur selon le danger (rouge, vert, orange).
- Chaque boss a un thème musical orchestral qui monte d'intensité à chaque phase.
- Étourdi : boss à genoux, étoiles/étincelles, son grave ; c'est le moment de tout lâcher.

### Modèles, animations et sons (comportement actuel, 2026-11-18)

Chaque boss porte un modèle 3D riggé et animé à la place des formes simples de sa scène. Rien ne change dans les
règles : le modèle lit l'état du boss et ne décide rien (ADR-0005, ADR-0006). Les formes simples restent dans la scène
pour le code de jeu, elles ne sont plus dessinées.

- **Fabrication** : `tools/blender/build_bosses.py` (même atelier que les ennemis : pièces dures, une pièce = un os,
  texture peinte cuite, matériau lumineux à part). Sortie : `assets/models/bosses/bos_<id>_rig.glb`. Aperçu rapide :
  `python3 tools/blender/build_bosses.py <id> --preview face@ dos@ face@<clip>:<t>`.
- **Réglages** : `bosses.json` > `<boss>` > `model` (scène, échelle, clips en boucle, cadence des pas, couleur du
  liseré de préparation, éclat au repos et en fin de préparation, luminosité). Un boss sans bloc `model` garde ses formes simples.
- **Clips joués d'après l'état** (`src/gameplay/bosses/boss_model.gd`) :

| État du boss | Clip | Détail |
|---|---|---|
| Entrée en scène | `intro` | étiré sur `intro_time` |
| Choix, repositionnement | `idle` ou `move` | `move` au-dessus de 0,4 m/s, vitesse du clip suivant la vitesse du boss |
| Préparation | `windup_<attaque>` | étiré sur la durée réelle de la préparation : la pose maximale tombe au moment du coup |
| Coup et récupération | `attack_<attaque>` | puis `recover` s'il existe (Astrarique ouverte), sinon `idle` |
| Changement de phase | `phase` | |
| Étourdi | `stunned` | l'éclat des yeux, de la gueule ou du cœur tombe à 35 % |
| Coup reçu | `hit` | seulement hors préparation et hors coup : un télégraphe n'est jamais masqué |
| Mort | `death` | la dépouille reste 3 s, puis s'enfonce dans le sol |

- **Lisibilité** : l'éclat du matériau lumineux (yeux, gueule, cœur) monte pendant toute la préparation (jusqu'à
  ×2,5) ; le gonflement ou le tremblement du corps que posent déjà les scripts des boss (Mère-Crachat qui gonfle avant
  l'orbe géant) s'applique au modèle ; le liseré de
  préparation prend la couleur du danger du boss (rouge Contremaître, vert acide Mère-Crachat, violet Astrarique,
  orange Grand Recycleur).
- **Sons** : un son par clip, `bos_<id>_<clip>`, plus `bos_<id>_step` pendant la marche. Ils sont générés par synthèse
  (`tools/audio/gen_boss_sfx.py`, aucun échantillon tiers) et s'ajoutent au signal générique `telegraph`, qui reste
  l'alerte commune. Palettes : fer, vapeur et corne d'usine (Contremaître) ; cuve qui bout, crachats, valve
  (Mère-Crachat) ; cloches de verre, bourdon, pierre (Astrarique) ; moteur, engrenages, tôle broyée (Grand Recycleur).
  Les sons de préparation durent le temps de la préparation et montent jusqu'au coup.
- **Budget** : 7 000 à 13 000 triangles par boss, une texture 2048, deux matériaux (ADR-0012).
- **À valider par Juan David** : le mixage et le caractère des sons à l'oreille (ils n'ont pas pu être écoutés dans le
  cloud), le rythme des animations manette en main.

## Game Feel

Chaque attaque doit avoir **un contre clair** et une fenêtre de punition après. Mourir face à un boss doit être « ma faute ».
Le déséquilibre transforme la maîtrise (renvois, finishers, dos) en un moment de puissance très visible.

## UI Requirements

- Barre de vie du boss en haut de l'écran, avec nom, marqueurs de phase et jauge de déséquilibre en dessous.
- Bannière d'entrée (nom + sous-titre sarcastique), annonce de phase.

## Cross-References

`design/gdd/gestion-de-partie.md` (calendrier, rage, victoire), `design/gdd/vagues-et-apparitions.md` (R11),
`design/gdd/ia-ennemie.md` (squelette, menace), `design/gdd/combat-et-degats.md`, `design/gdd/objets-et-raretes.md`.

## Acceptance Criteria

*Rédigés en mode lean. Tests dans `tests/unit/bosses/` et `tests/integration/bosses/`.*

| # | Couvre | Critère (**Étant donné** / **Quand** / **Alors**) | Type de test |
|---|---|---|---|
| CA-01 | R1 | **Étant donné** 1 000 graines, **quand** on tire les boss de 10:00 et 20:00, **alors** ils sont toujours différents, et chaque boss de mi-parcours apparaît dans 50 % ± 3 % des cas à 10:00. | Logique — `test_boss_pick.gd` |
| CA-02 | R2 | **Étant donné** l'arrivée d'un boss, **quand** on frappe pendant les 2 s d'entrée, **alors** aucun dégât n'est pris et il n'attaque pas. | Intégration — `test_boss_intro.gd` |
| CA-03 | R3 | **Étant donné** 500 attaques de chaque boss, **quand** on mesure les préparations, **alors** aucune n'est sous 30 ticks. | Logique — `test_boss_telegraph.gd` |
| CA-04 | R4, F3 | **Étant donné** 10 000 tirages d'attaques, **quand** on regarde les suites, **alors** jamais 3 fois la même de suite et seules des attaques prêtes de la phase courante sont tirées. | Logique — `test_boss_selection.gd` |
| CA-05 | R5 | **Étant donné** le Contremaître à 51 % de PV, **quand** un coup le ferait passer à 30 %, **alors** il s'arrête à 50 %, devient invulnérable 1,5 s, puis utilise les attaques de phase 2. | Logique — `test_boss_phase.gd` |
| CA-06 | R6, F2 | **Étant donné** un boss solo, **quand** il reçoit 2 orbes renvoyés et 4 finishers en 5 s, **alors** il est étourdi 3 s et subit ×1,25 ; la jauge revient à 0 ; aucun recul ne l'interrompt. | Logique — `test_boss_stagger.gd` |
| CA-07 | Mère-Crachat | **Étant donné** un orbe géant, **quand** il est frappé 2 fois, **alors** il continue vers le héros ; à la 3ᵉ, il repart vers le boss et lui inflige 150 dégâts. | Intégration — `test_giant_orb.gd` |
| CA-08 | Contremaître | **Étant donné** une onde de marteau, **quand** le héros saute au bon moment ou dashe au travers, **alors** aucun dégât ; immobile au sol, 25 dégâts. | Intégration — `test_shockwave_jump.gd` |
| CA-09 | R9 | **Étant donné** la mort d'un boss de 10:00, **quand** la récompense est donnée, **alors** chaque héros reçoit une offre dont toutes les cartes sont au moins épiques, puis les vagues reprennent après 6 s. | Intégration — `test_boss_reward.gd` |
| CA-10 | R1, Gestion | **Étant donné** la mort du Grand Recycleur, **quand** le tick est résolu, **alors** `match_won` est émis une seule fois. | Intégration — `test_final_boss_win.gd` |
| CA-11 | R8 | **Étant donné** l'horloge à 32:00, **quand** le boss frappe pour 30, **alors** 30 × 1,2 = 36 ; à 45:00 le multiplicateur ne dépasse pas ×2 (si la partie n'est pas déjà finie). | Logique — `test_boss_rage.gd` |
| CA-12 | R10, F4 | **Étant donné** N = 2, **quand** le boss de 10:00 apparaît, **alors** 13 650 PV et un seuil de déséquilibre de 150. | Logique — `test_boss_coop.gd` |
| CA-13 | R11 | **Étant donné** la même graine et les mêmes entrées, **quand** on rejoue un combat de boss, **alors** la suite d'attaques est identique. | Intégration — `test_boss_determinism.gd` |

**Classement** : 7 **Logique** et 6 **Intégration**, tous bloquants pour le MVP (CA-12 en attente jusqu'à l'Alpha).
Durées visées des combats (F1) : simulation + test de jeu.

## Open Questions

1. Valeurs de PV (F1) : calibrage à faire dès qu'un build moyen est mesurable en jeu.
2. Faut-il un 3ᵉ boss de mi-parcours dès le MVP pour plus de variété ?
3. Noms et sous-titres sarcastiques définitifs.
4. Le boss final doit-il avoir une **variante** tirée à graine (ex. 2 ordres de phases) pour renforcer la rejouabilité ?
