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
l'onde de choc, esquive le grappin et le punit pendant qu'il est ancré, casse les œufs de la Mère-Crachat et la met à genoux. La fin de
partie est un vrai combat de fin, pas une vague de plus.

## Detailed Design

### Core Rules

1. **Calendrier** (Gestion de partie F1) : boss A à 10:00, boss B à 20:00, boss final après la vague 20 (au plus tard
   27:00). A et B sont tirés dans le flux `boss` parmi les boss de mi-parcours du biome, **sans répétition** ; B est la
   version « renforcée » (PV et dégâts de son créneau, F1).
2. **Entrée en scène** : bannière avec nom et sous-titre sarcastique, 2 s pendant lesquelles le boss apparaît (invulnérable,
   n'attaque pas). Les ennemis encore présents restent.
   **Décision de Juan David (2026-12-04)** : plus de sous-titre sarcastique (« c'est ridicule ») et une vraie arrivée :
   `intro_time` passe à 4 s (4,5 s pour le boss final). Le boss sort de terre pendant que le sol gronde et tremble,
   puis un impact (onde d'air, débris, éclair) lance la carte NOM et le remplissage de la barre
   (`src/vfx/boss_arrival.gd`, `feedback.json > boss_arrival`). CA-02 suit `intro_time`, pas « 2 s ».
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
10. **Coop** : PV ×(1 + 1,35 × (N − 1)) ; déséquilibre requis ×(1 + 1,35 × (N − 1)) (données v28 du 2026-11-22, GDD
    Multijoueur PVE B1, B2, A6 : le boss ne vise qu'un héros tant que B4 n'est pas codé ; 1,0 avec B4 ; 0,75 et 0,5 avant).
11. **Hasard à graine** : choix des boss, tirages d'attaques et variantes dans `boss`. Même graine + mêmes actions →
    même combat.

### Les boss (refonte du 2026-11-18)

Décision de Juan David (2026-11-18) : les boss gardent leurs noms et leur famille visuelle (celle des ennemis du jeu :
fer sombre riveté, laiton, chiffons rouges, lueur à la couleur du danger ; l'Astrarique en pierre pâle et or comme la
Cour), mais leurs silhouettes sont refaites, ils font 3 à 5 fois la taille d'un héros, et **toutes leurs attaques
sont nouvelles**. Les valeurs ci-dessous sont celles de `assets/data/bosses.json` au moment de la refonte.

**Le Contremaître** (mi-parcours, corps à corps, rouge) — « le chantier te tombe dessus ». **Audit AAA point 14 (2026-12-11)** : modèle ×1,5 (`model.scale` 3,15, capsule 2,55 × 7,8 m), portées agrandies
en proportion (pilon 4 m à 5,5 m devant lui, moulinet 4,5 à 10,5 m, coulée 2,6 m + 14 m), deux attaques ajoutées (Bélier, Chute
de la presse) ; pendant tout combat de boss la caméra recule de 2,6 m et s'ouvre de 6° (`feedback.json > boss_fight_camera`).
Clips prêtés en attendant des clips dédiés (`model.clip_alias`). Colosse asymétrique : bras
droit en pilon de presse, bras gauche en flèche de grue avec chaîne et crochet, poitrine-fourneau grillagée.
| Attaque (`id`) | Télégraphe | Effet | Contre |
|---|---|---|---|
| Grappin (`hook`) | Ligne rouge 14 m, 0,7 s | Le crochet part (30 m/s). Touché : le héros est tiré à 3 m devant lui (12 phys.), puis coup de pilon annoncé 0,5 s. Raté : crochet planté, il reste **ancré 1,6 s** | Pas de côté ; dash pour sortir du cercle ; le punir tant qu'il est ancré |
| Marche du pilon (`pilon`) | Cercles rouges successifs (rayon 3,5 m, 4 m devant lui), 0,55 s d'écart ; il avance entre chaque | 3 impacts à 26 phys. ; le dernier lance une onde en anneau (2 → 11 m, 24 phys.) | Reculer en diagonale, **sauter** l'onde finale |
| Moulinet (`chain`) | Couronne rouge de 4 à 9 m, 0,8 s | La chaîne balaie la couronne à ras du sol pendant 2 tours de 0,9 s : 22 phys. et recul, une fois par tour | Se coller à lui (moins de 4 m), sortir, ou sauter |
| Coulée (`furnace`, phase 2) | 5 couloirs orange en étoile (12 m × 1,8 m), 0,9 s | Les couloirs s'embrasent (30 feu) et brûlent 2 s (16 feu/s) ; puis il est essoufflé 1,5 s, fourneau ouvert : dégâts reçus ×1,5 | Se placer entre deux couloirs, puis le punir |
| Bélier (`ram`, 2026-12-11) | Couloir rouge de 4 m de large, du boss à travers le héros jusqu'au mur (10 à 40 m), 1,0 s | Il traverse l'arène à 19 m/s : 34 phys. et éjection sur le côté ; au mur (ou contre un obstacle bas), onde à sauter (8 m, 18 phys.) puis **coincé 1,4 s**. Phase 2 : il revise le héros (0,6 s) et repart une 2e fois | Pas de côté, se cacher derrière un obstacle bas pour l'arrêter plus tôt, le punir coincé |
| Chute de la presse (`leap`, phase 2, 2026-12-11) | Disque rouge (rayon 4,5 m) qui suit le héros sur 60 % des 0,9 s, puis se fige | Saut de 1 s à 7 m de haut, impact 32 phys. puis onde à sauter (4 → 14 m, 22 phys.) | Sortir du disque après qu'il se fige, sauter l'onde |
| *Hors de portée* | — | Au-delà de 15 m (aucune attaque à portée), il marche 2,2 fois plus vite | On ne le promène pas à distance |
| *Phase 2 (≤ 50 %)* | — | Siffle 2 Faucheurs au changement de phase ; le pilon frappe 4 fois ; un grappin raté finit en Moulinet une fois sur deux ; la Coulée devient disponible | Garder ses distances après un grappin raté |

**La Mère-Crachat** (mi-parcours, distance, vert acide) — « elle noie l'arène ». Chaudron sur six pattes, gueule
dentée géante, œufs-cuves sur le dos, haute cheminée à volant.
| Attaque (`id`) | Télégraphe | Effet | Contre |
|---|---|---|---|
| Mortier (`mortar`) | 5 cercles verts (rayon 2,2 m) autour d'un héros, 0,9 s + 0,5 s de vol | Les crachats retombent en cloche (22 faille) et laissent des **flaques d'acide** (rayon 1,7 m, vert sombre translucide) 6 s (10 faille/s) ; 10 flaques au plus, les plus vieilles disparaissent | Sortir des cercles ; gérer l'espace qui se réduit |
| Laser verrouillé (`jet`) | Charge de 3 s : la gueule chauffe et aspire l'énergie, le sol tremble ; une cible **verticale**, à hauteur du buste, suit **un seul** héros (tiré au hasard ; aucun cercle au sol) avec un trait de visée qui file jusqu'au mur, puis se fige à 2,2 s (son de verrou) et un couloir vert couvre toute la ligne ; 0,8 s pour en sortir | Énorme laser horizontal de la gueule jusqu'au mur (≤ 70 m, 4,5 m de large ; rendu en volume : cœur fin, gaine verte, hélices, tête du boss visible), 2 s : 18 faille toutes les 0,25 s à **tous** les héros dedans, éjectés sur le côté ; caméra qui vibre. Retours de Juan David du 2026-12-10 | Sortir du couloir sur le côté (dash) dès le verrou |
| Couvée (`brood`) | 3 petits cercles verts autour d'elle, 0,7 s | Pond 3 œufs (300 PV). Intact après 4 s, un œuf éclot en Tireur ; brisé, il l'éclabousse : +20 de déséquilibre | Casser les œufs vite |
| Gorgée (`gulp`, phase 2) | Anneau vert qui se resserre, 1,4 s | Aspire les héros 2 s et **ravale toutes les flaques** ; recrache ensuite 1 gros orbe lent par tranche de 3 flaques (1 à 4, 36 faille). Gueule ouverte : les coups venus de face font ×2 | Dasher à contre-courant ou frapper la gueule ; éviter les orbes |
| *Phase 2 (≤ 50 %)* | — | Mortier de 8 crachats ; après chaque attaque elle bondit vers le point le plus loin du héros parmi 3 positions ; la Gorgée devient disponible | La rejoindre vite après le bond |

**Le Grand Recycleur** (final, 3 phases, orange) — « l'arène devient sa mâchoire ». Broyeur sur chenilles,
gueule-presse verticale à tambours incandescents, deux bras de grue à griffes, électro-aimant en couronne.
| Phase | Attaque (`id`) | Télégraphe | Effet | Contre |
|---|---|---|---|---|
| 1+ | Griffes (`claws`) | Deux cercles rouges (avant-gauche, avant-droit, rayon 3,5 m), 0,8 s, puis un cercle central (4,5 m) | Trois impacts à 30 phys. (0 s, 0,45 s, 1,05 s) ; le dernier lance une onde à sauter | Changer de côté, sauter l'onde |
| 1+ | Presse (`press`) | Rectangle rouge frontal 5 × 9 m, 0,9 s | 45 phys. et gros recul ; la mâchoire reste coincée (récupération 1,9 s) | Sortir par le côté ; punir flancs et dos |
| 1+ | Compactage (`cubes`) | 3 carrés orange 2 × 2 m, 0,9 s | Recrache 3 cubes de ferraille (25 phys. à l'impact) qui **restent** comme obstacles destructibles (600 PV, 5 au plus) | S'abriter derrière : ils arrêtent les scies |
| 2+ | Scies (`saws`) | 2 lignes orange courtes, 0,7 s | 2 disques roulent 6 s en rebondissant sur les bords et les cubes (18 phys. au contact, **sautables**) ; un rebond abîme le cube | Sauter, dasher, casser leur trajectoire avec un cube |
| 2+ | Aimant (`magnet`) | Lignes orange de chaque cube vers lui, 0,8 s (il faut au moins 2 cubes) | Rappelle tous les cubes en ligne droite (30 phys. si l'un percute un héros) ; les cubes sont détruits à l'arrivée | Ne pas rester entre un cube et lui |
| 3 | Fonte (`meltdown`) | Il se cabre, anneau orange, 1,0 s | 3 ondes de feu à sauter (à 0 s, 0,6 s et 1,5 s, 30 feu) ; puis il évacue la chaleur : exposé 2,5 s, dégâts reçus ×1,5 | Sauter trois fois, puis tout lâcher |
Phase 2 (≤ 66 %) : broyeurs au bord de l'arène (inchangé). Phase 3 (≤ 33 %) : récupérations plus courtes, 2 Faucheurs
toutes les 10 s (inchangé).

**L'Astrarique** (rencontre de la Cour des astres morts, Faille violette) — « le ciel a ses horaires ». Coupole de
pétales de pierre fissurés d'or, masque rayonnant, poids d'astéroïdes, petites lunes en orbite. **Fermée, elle
n'encaisse que 10 % des dégâts** (`guard > closed_damage_mult` ; décision de Juan David du 2026-12-10, elle était
intouchable et rien ne le montrait) ; elle s'ouvre pendant la récupération qui suit chaque attaque (1,2 s après Orbites
et Pendule, 3 s après Alignement et Cadran) et pendant l'Étourdi. Fermée, une coque violette l'entoure et s'illumine à
chaque coup ; la barre de vie du HUD se voile de violet, se hachure et affiche « PROTÉGÉE · DÉGÂTS ×0,1 », puis
« OUVERTE ! FRAPPE » à l'ouverture.
| Attaque (`id`) | Télégraphe | Effet | Contre |
|---|---|---|---|
| Orbites (`orbits`) | 2 cercles violets fins (rayons 5 et 9 m), 0,8 s | Deux anneaux d'orbes-lunes tournent 5 s en sens opposés, avec des trous (12 faille au contact) ; un troisième anneau à 13 m en phase 2 | Se caler dans un trou et tourner avec, ou dasher entre deux orbes |
| Pendule (`pendulum`) | Lignes violettes successives (24 × 2,5 m) passant par un héros, 0,7 s chacune, décalées de 0,5 s | Un poids d'astéroïde balaie chaque ligne (20 faille, recul) ; 3 lignes, 4 en phase 2 | Pas de côté à chaque ligne, sans se remettre dans la suivante |
| Alignement (`alignment`) | 3 marques s'allument une à une sur une droite passant par un héros, 1,2 s | Un rayon traverse toute la droite (30 m, 26 faille) ; puis elle s'ouvre 3 s | Sortir de l'axe ; foncer la punir |
| Cadran (`dial`) | Le sol est découpé en 4 quartiers (rayon 14 m), 2 opposés s'allument 1,0 s | Les quartiers allumés détonent (24 faille), puis les autres 0,8 s plus tard ; puis elle s'ouvre 3 s ; 6 secteurs en phase 2 | Se placer dans un quartier éteint, puis changer de quartier |

Accessoires des attaques (grappin, œuf, cube, scie, poids) : `assets/models/bosses/props/`, déclarés dans
`bosses.json > <boss> > props`, avec une primitive de repli si le fichier manque. Géométrie des zones et marques au
sol : `src/gameplay/bosses/boss_zones.gd` ; œufs et cubes destructibles : `boss_egg.gd` (leur casse ne compte pas comme
une élimination).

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
| 10:00 | 11 500 | ×1,0 | 60 – 90 s |
| 20:00 | 30 500 | ×1,4 | 60 – 90 s |
| Final | 94 000 | ×1,6 | 120 – 180 s |
Calibrage (2026-11-08, `tests/balance/boss_ttk_test.gd`) : DPS brut simulé d'un build moyen (niveau + objets tirés avec les poids de rareté) ≈ 105 à 10 min, 200 à 20 min, 250 à 25 min, temps effectif de frappe 60 % → durées de 79 s / 78 s / 160 s. **Recalibré le 2026-11-09** après la migration du catalogue d'objets (F5 du GDD Objets : Frénésie +25 %, Œil du Chasseur, Cœur de Réacteur ×1,5) : DPS brut ≈ 137 / 333 / 459, PV 7 800 / 18 500 / 51 000 → 75 s / 74 s / 151 s. L'hypothèse initiale (160 / 260 / 320) était trop optimiste pour les données actuelles. **Recalibré le 2026-11-15** (affinités par héros, transformations de build et rééquilibrage des objets, GDD Objets R13-R15 ; le modèle compte désormais les stats des transformations) : DPS brut ≈ 199 / 562 / 748, PV 7 800 / 22 000 / 60 000 → 65 s / 65 s / 134 s. À confirmer en test de jeu. **Recalibré le 2026-11-22** (GDD Multijoueur PVE, A6) : cible = build
« moyen réel » de **chacun des quatre héros** (Failles, forge, Uniques comptés, `tests/balance/balance_model.gd`), après les
freins de puissance (rendements décroissants, hâte, 1 Unique, Faille rare ou mieux) : PV 11 500 / 30 500 / 94 000 →
66 – 79 s / 67 – 80 s / 128 – 167 s selon le héros.

**F2 — Déséquilibre** : gains par coup qui touche : coup normal +1, finisher +8, lame boomerang +3 (+6 si elle touche le
**dos**, angle > 120° avec l'avant du boss), projectile renvoyé +25, interruption impossible. Seuil `100 × (1 + 1,35 (N − 1))` (v28 ; 0,5 avant le 2026-11-22).
Baisse : −5 par seconde hors *Étourdi*. Étourdi : 3 s, dégâts reçus ×1,25.
*Exemple* : solo, 3 œufs brisés de la Mère-Crachat (60) + 5 finishers (40) = 100 → étourdie.

**F3 — Sélection** : poids de chaque attaque dans les données ; une attaque utilisée voit son poids × 0,5 pour le tirage
suivant ; interdiction de 3 répétitions de suite ; si aucune attaque n'est prête, le boss se repositionne 0,5 s.

**F4 — Coop** : `PV = PV_créneau × (1 + 1,35 × (N − 1))` → N = 2 : ×2,35 ; N = 4 : ×5,05 (données v28 ; 0,75 avant le
2026-11-22 : ×1,75 / ×3,25).

## Edge Cases

- **Boss qui arrive alors que les héros sont tous morts / en réapparition** : l'entrée est retardée jusqu'au retour d'un héros.
- **Boss de 10:00 pas encore mort à 20:00** : le boss de 20:00 attend la mort du premier ; l'horloge des vagues est gelée
  pendant tout combat de boss, l'horloge de partie (rage, plafond de 40:00) continue.
- **Grappin du Contremaître raté** : le crochet se plante au bout de sa course, il reste ancré 1,6 s (voulu : fenêtre de punition).
- **Œuf ou cube détruit** : ce n'est pas un ennemi, sa casse ne compte ni comme élimination ni pour les effets « à la mort ».
- **Seuil de phase franchi pendant l'Étourdi** : l'étourdissement se termine d'abord, puis le changement de phase
  (une seule phase à la fois). D'ici là, les coups continuent de faire des dégâts (×1,25) jusqu'au seuil suivant ;
  avant la dernière phase, le boss reste à 1 PV au moins. Un coup qui ne retire aucun PV ne compte pas comme touché
  (pas de jauge d'ultime). *2026-12-04, décision de Juan David (audit point 7) : avant, tous ces coups faisaient 0.*
- **Dégâts qui feraient sauter une phase** (gros coup) : les PV s'arrêtent au seuil, le reste est perdu (pas de saut de phase).
  Pendant l'Étourdi avec un changement en attente, l'arrêt se fait au seuil suivant : jamais deux phases d'un coup
  (2026-12-04, décision de Juan David).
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
| PV par créneau | 11 500 / 30 500 / 94 000 | ±10 % | Durée des combats |
| Dégâts par créneau | ×1,0 / 1,4 / 1,6 | — | Menace |
| Télégraphe minimal | 0,5 s | 0,4 – 0,8 | Lisibilité |
| Seuils de phase | 50 % ; 66 / 33 % | — | Rythme du combat |
| Déséquilibre : seuil / baisse / durée / bonus | 100 / 5 par s / 3 s / +25 % | — | Récompense de maîtrise |
| Coop : PV / déséquilibre par joueur en plus | +135 % / +135 % | 0,9 – 1,35 / 0,8 – 1,4 | Difficulté en groupe (1,0 / 1,0 quand les attaques viseront chaque héros) |
| Rareté minimale de l'offre de boss | épique | rare – légendaire | Moment fort du build |

## Visual/Audio Requirements

- Silhouettes immenses et lisibles (×3 – ×5 la taille d'un héros) ; télégraphes de couleur selon le danger (rouge, vert, orange).
- Chaque boss a un thème musical orchestral qui monte d'intensité à chaque phase.
  Comportement actuel (2026-12-03) : pour un thème par couches, base seule pendant l'entrée, base + percussions en
  phase 1, toutes les couches à la dernière phase (`audio.json > music > boss_layers`). Les pistes locales du PC
  (`combat_<boss>.wav`, `combat_final.wav`) restent des pistes uniques.
- Étourdi : boss à genoux, étoiles/étincelles, son grave ; c'est le moment de tout lâcher.

### Modèles, animations et sons (comportement actuel, 2026-11-18)

Chaque boss porte un modèle 3D riggé et animé à la place des formes simples de sa scène. Rien ne change dans les
règles : le modèle lit l'état du boss et ne décide rien (ADR-0005, ADR-0006). Les formes simples restent dans la scène
pour le code de jeu, elles ne sont plus dessinées.

- **Fabrication** : `tools/blender/build_bosses.py` appelle un fichier par boss (`boss_<id>.py`) ; les formes courbes,
  chaînes, engrenages, dents et rivets viennent de `boss_forge.py`, les accessoires d'attaque de `boss_props.py` (même
  atelier que les ennemis : une pièce = un os, texture peinte cuite, matériau lumineux à part). Sortie :
  `assets/models/bosses/bos_<id>_rig.glb` et `assets/models/bosses/props/bos_prop_<nom>.glb`. Aperçu rapide :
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
  ×2,5) ; le liseré de
  préparation prend la couleur du danger du boss (rouge Contremaître, vert acide Mère-Crachat, violet Astrarique,
  orange Grand Recycleur).
- **Sons** : un son par clip, `bos_<id>_<clip>`, plus `bos_<id>_step` pendant la marche. Ils sont générés par synthèse
  (`tools/audio/gen_boss_sfx.py`, aucun échantillon tiers) et s'ajoutent au signal générique `telegraph`, qui reste
  l'alerte commune. Palettes : fer, chaîne, vapeur et souffle de fourneau (Contremaître) ; cuve qui bout, crachats, ponte, aspiration
  (Mère-Crachat) ; cloches de verre, bourdon, pierre (Astrarique) ; moteur, engrenages, scies, tôle broyée (Grand
  Recycleur). 60 sons au total.
  Les sons de préparation durent le temps de la préparation et montent jusqu'au coup.
- **Budget** : 11 000 à 16 000 triangles par boss (plafond 50 000), une texture 2048, deux matériaux (ADR-0012).
- **Taille** : 3 à 5 fois un héros (`model.scale` 1,75 à 2,4) ; les volumes de collision des scènes ont été agrandis
  en conséquence.
- **À valider par Juan David** : le mixage et le caractère des sons à l'oreille (ils n'ont pas pu être écoutés dans le
  cloud), le rythme des animations manette en main, et la difficulté des nouvelles attaques (valeurs posées par
  calcul, jamais jouées par un humain).

## Game Feel

Chaque attaque doit avoir **un contre clair** et une fenêtre de punition après. Mourir face à un boss doit être « ma faute ».
Le déséquilibre transforme la maîtrise (renvois, finishers, dos) en un moment de puissance très visible.

## UI Requirements

- Barre de vie du boss en haut de l'écran, avec nom, marqueurs de phase et jauge de déséquilibre en dessous.
- Bannière d'entrée (nom + sous-titre sarcastique), annonce de phase.
- **Boss épiques (comportement actuel, 2026-12-03, à valider par Juan David)** : la barre de vie (`hud_boss_bar.gd`,
  `hud.json > boss_bar`) a un cadre en pointe, une vie en dégradé, une traîne claire des dégâts récents, des marques de
  phase en losange qui éclatent au franchissement, « PHASE II » à gauche et le pourcentage à droite ; elle se remplit de
  0 à 100 % pendant l'entrée. L'entrée et chaque phase ont une carte plein écran (`hud_boss_show.gd`,
  `feedback.json > boss_show`) : épithète au-dessus et NOM, puis NOM + « PHASE II » (sous-titres et titres de phase
  retirés le 2026-12-04 à la demande de Juan David) ; à la mort, gel plus long sans carte (l'offre de récompense ou l'écran de fin s'ouvrent aussitôt) ; bandes cinéma, flash à la couleur du boss (photosensibilité respectée),
  secousse, gel d'image court du boss et de la caméra (pas de ralenti global : ADR-0005). Épithètes et titres de phase :
  propositions, à valider (Open Questions n° 3).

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
| CA-06 | R6, F2 | **Étant donné** un boss solo, **quand** 3 œufs de la Mère-Crachat sont brisés et qu'il reçoit 5 finishers en 5 s, **alors** il est étourdi 3 s et subit ×1,25 ; la jauge revient à 0 ; aucun recul ne l'interrompt. | Logique — `test_boss_stagger.gd` |
| CA-07 | Mère-Crachat | **Étant donné** un œuf de la Couvée, **quand** il est brisé avant 4 s, **alors** aucun Tireur n'apparaît et la jauge de déséquilibre monte de 20 ; intact à 4 s, il éclot en Tireur. La Gorgée ravale les flaques : 6 flaques → 2 orbes. | Intégration — `boss_new_attacks_test.gd` |
| CA-08 | Contremaître | **Étant donné** l'onde du dernier coup de pilon, **quand** le héros saute au bon moment ou dashe au travers, **alors** aucun dégât ; immobile au sol, 24 dégâts. Un grappin raté l'ancre 1,6 s. | Intégration — `boss_fight_test.gd`, `boss_new_attacks_test.gd` |
| CA-09 | R9 | **Étant donné** la mort d'un boss de 10:00, **quand** la récompense est donnée, **alors** chaque héros reçoit une offre dont toutes les cartes sont au moins épiques, puis les vagues reprennent après 6 s. | Intégration — `test_boss_reward.gd` |
| CA-10 | R1, Gestion | **Étant donné** la mort du Grand Recycleur, **quand** le tick est résolu, **alors** `match_won` est émis une seule fois. | Intégration — `test_final_boss_win.gd` |
| CA-11 | R8 | **Étant donné** l'horloge à 32:00, **quand** le boss frappe pour 30, **alors** 30 × 1,2 = 36 ; à 45:00 le multiplicateur ne dépasse pas ×2 (si la partie n'est pas déjà finie). | Logique — `test_boss_rage.gd` |
| CA-12 | R10, F4 | **Étant donné** N = 2, **quand** le boss de 10:00 apparaît, **alors** 13 650 PV et un seuil de déséquilibre de 150. | Logique — `test_boss_coop.gd` |
| CA-13 | R11 | **Étant donné** la même graine et les mêmes entrées, **quand** on rejoue un combat de boss, **alors** la suite d'attaques est identique. | Intégration — `test_boss_determinism.gd` |

**Classement** : 7 **Logique** et 6 **Intégration**, tous bloquants pour le MVP (CA-12 en attente jusqu'à l'Alpha).
Durées visées des combats (F1) : simulation + test de jeu.

## Historique des réglages de `assets/data/bosses.json` (2026-12-10, audit AAA constat 25)

Les champs `_doc` / `_<clé>` de ce fichier ne gardent qu'une ligne par réglage (ce que c'est, l'unité, le sens). Le texte long d'avant, qui mêlait explication et historique des audits, est conservé ici tel quel, à raison d'une entrée par champ (chemin dans le JSON, puis l'ancien texte). Aucune valeur de réglage n'a changé.

- **`bosses.json` `stagger/_tag_gains_doc`** : Gains par étiquette des autres kits (audit du 2026-12-04, point 8 : seuls la lame, le finisher et le renvoi du Fantassin avaient un gain, les autres kits remplissaient la jauge 1,3 à 1,5 fois plus lentement). Calibrés pour qu'à niveau 1 sans objet, sans ultime ni renvoi, chaque héros gagne autant de jauge par seconde que le Fantassin (~12/s) à ±15 % : coups/s = DPS mesuré au banc (heroes/<id>.json > balance > measured) ÷ dégâts moyens du coup, × gain. Brèche 11,5/s (×0,96), Sévère 12,0/s (×1,00), Demain-9 12,2/s (×1,01). Test : tests/unit/bosses/boss_stagger_kits_test.gd. Étiquette absente : gain_normal.
- **`bosses.json` `astrarique/model/_doc`** : Modèle 3D riggé (tools/blender/build_bosses.py, src/gameplay/bosses/boss_model.gd) : scene = GLB ; scale = agrandissement en jeu (le modèle est construit à 2 m environ) ; loops = clips d'attaque joués en boucle pendant la phase active ; step_interval = secondes entre deux pas sonores en marche (0 = aucun) ; telegraph = couleur du liseré de préparation ; glow = éclat au repos du matériau lumineux (yeux, gueule, cœur) ; glow_boost = éclat ajouté en fin de préparation (×(1 + glow_boost)) ; brightness = éclaircissement de la texture peinte (1 = tel quel, absent = 1) ; offset_y = décalage vertical du modèle en mètres (absent = 0).
- **`bosses.json` `contremaitre/chaine_vivante/_doc`** : Chaîne vivante du modèle robot (bos_contremaitre_robot.glb, 2026-12-09 ; src/gameplay/bosses/chaine_vivante.gd) : SpringBoneSimulator3D sur les os chaine_1 → crochet, repère du monde (la chaîne traîne quand le boss bouge). stiffness = retour vers la pose animée (bas = libre) ; drag = amortissement ; gravity = m/s² ressentis ; radius = épaisseur des maillons pour les collisions (m, repère du GLB) ; end_length = prolongement du bout du crochet ; collisions = capsules os → os (rayon m) que la chaîne ne traverse pas ; teleport_m = saut au-delà duquel la chaîne est remise au repos. Pas encore branché sur le boss : le modèle robot attend ses animations.
- **`bosses.json` `contremaitre/model/_doc`** : Modèle 3D riggé (tools/blender/build_bosses.py, src/gameplay/bosses/boss_model.gd) : scene = GLB ; scale = agrandissement en jeu (le modèle est construit à 2 m environ) ; loops = clips d'attaque joués en boucle pendant la phase active ; step_interval = secondes entre deux pas sonores en marche (0 = aucun) ; telegraph = couleur du liseré de préparation ; glow = éclat au repos du matériau lumineux (yeux, gueule, cœur) ; glow_boost = éclat ajouté en fin de préparation (×(1 + glow_boost)) ; brightness = éclaircissement de la texture peinte (1 = tel quel, absent = 1) ; offset_y = décalage vertical du modèle en mètres (absent = 0).
- **`bosses.json` `contremaitre/model/materials/_doc`** : Audit 2026-12-04 point 44 (src/core/toon.gd > material_settings) : acier patiné au lieu du plâtre rosé (brightness 1,15 et bridage rugosité ≥ 0,75 / métal ≤ 0,15 blanchissaient la texture) ; glow abaissé de 1,2 à 0,6 : la grille rouge saturait en rose. Mêmes clés que enemies.json > materials.
- **`bosses.json` `contremaitre/adaptive/_doc`** : Contres du Contremaître (GDD Boss adaptatifs R3) : habitude d'esquive du héros visé -> attaque dont le poids est multiplié par (1 + force). Gauche / droite : la chaîne tournoyante balaie les côtés ; arrière : le crochet attrape à distance ; avant : le pilon frappe au contact. À valider par Juan David (le GDD citait une « Charge » que ce boss n'a pas).
- **`bosses.json` `mere_crachat/model/_doc`** : Modèle 3D riggé (tools/blender/build_bosses.py, src/gameplay/bosses/boss_model.gd) : scene = GLB ; scale = agrandissement en jeu (le modèle est construit à 2 m environ) ; loops = clips d'attaque joués en boucle pendant la phase active ; step_interval = secondes entre deux pas sonores en marche (0 = aucun) ; telegraph = couleur du liseré de préparation ; glow = éclat au repos du matériau lumineux (yeux, gueule, cœur) ; glow_boost = éclat ajouté en fin de préparation (×(1 + glow_boost)) ; brightness = éclaircissement de la texture peinte (1 = tel quel, absent = 1) ; offset_y = décalage vertical du modèle en mètres (absent = 0).
- **`bosses.json` `grand_recycleur/model/_doc`** : Modèle 3D riggé (tools/blender/build_bosses.py, src/gameplay/bosses/boss_model.gd) : scene = GLB ; scale = agrandissement en jeu (le modèle est construit à 2 m environ) ; loops = clips d'attaque joués en boucle pendant la phase active ; step_interval = secondes entre deux pas sonores en marche (0 = aucun) ; telegraph = couleur du liseré de préparation ; glow = éclat au repos du matériau lumineux (yeux, gueule, cœur) ; glow_boost = éclat ajouté en fin de préparation (×(1 + glow_boost)) ; brightness = éclaircissement de la texture peinte (1 = tel quel, absent = 1) ; offset_y = décalage vertical du modèle en mètres (absent = 0).
- **`bosses.json` `adaptive/_doc`** : Boss adaptatifs (GDD n° 13). Chaque esquive (dash) d'un héros est comptée selon la direction tenue, vue de sa caméra (dead_zone : longueur d'entrée minimale, sinon non comptée). F1 : une habitude est active si sa part >= threshold sur au moins min_observations esquives. F2 : force = clamp((part - threshold) / (1 - threshold), 0, 1) x force_max ; au plus max_habits habitudes, la 2e à second_force de sa force. F3 : poids de l'attaque-contre x (1 + force), seulement les poids (ni PV, ni dégâts, ni télégraphe). F4 : compteurs x decay_factor toutes les decay_period s de partie. Profils figés à l'apparition du boss et à chaque phase. lines : sous-titre dit une fois par habitude et par partie (un boss peut les remplacer dans son bloc adaptive.lines). enabled : false = boss scriptés purs.
- **`bosses.json` `targeting/_doc`** : Ciblage des boss (décision de Juan David du 2026-11-22 : « le boss change de cible en fonction de qui est le plus proche ou qui l'attire le plus », GDD Multijoueur PVE B4, GDD IA ennemie F1). Par-dessus enemies.json > ai.targeting : score = distance − threat_bonus (a frappé dans les 3 s) − damage_threat_bonus × part des dégâts récents (le plus gros auteur de dégâts gagne damage_threat_bonus m ; dégâts divisés par deux toutes les damage_half_life s). Hystérésis : changement seulement si le nouveau score est meilleur de switch_margin m et switch_cooldown s après le dernier changement. La garde de Brèche (guard_radius) reste prioritaire. lock_states : états du boss (enum State) pendant lesquels la cible ne change pas (de la préparation à la fin de l'attaque).
- **`bosses.json` `coop/_doc`** : Coop (GDD Boss scriptés F2, F4 ; GDD Multijoueur PVE B1, B2, B7) : PV × (1 + health_per_extra_hero × (N − 1)), seuil de déséquilibre × (1 + stagger_per_extra_hero × (N − 1)). 1,0 / 1,0 depuis le 2026-12-04 (×2 / ×3 / ×4 ; 1,35 du 2026-11-22 au 2026-12-03, 0,75 / 0,5 avant) : au test coop à 3 du 2026-12-03, la barre du boss bougeait à peine ; avec le ciblage à la menace (B4, `targeting`), un seul héros est visé, les autres frappent 60 à 80 % du temps, donc la coop dure 0,8 à 1,0 fois le solo (tests/balance/boss_ttk_test.gd) au lieu de 1,0 à 1,26 fois. k = s garde le nombre d'étourdissements par combat du solo. Choix délégué par Juan David le 2026-12-04, analyse dans design/gdd/multijoueur-pve.md > B7.

## Open Questions

1. Valeurs de PV (F1) : calibrage à faire dès qu'un build moyen est mesurable en jeu.
2. Faut-il un 3ᵉ boss de mi-parcours dès le MVP pour plus de variété ?
3. Noms et sous-titres sarcastiques définitifs.
4. Le boss final doit-il avoir une **variante** tirée à graine (ex. 2 ordres de phases) pour renforcer la rejouabilité ?
