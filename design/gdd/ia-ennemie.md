---
status: reverse-documented
source: src/gameplay/enemies/enemy_base.gd, enemy.gd, enemy_ranged.gd, projectile.gd
date: 2026-11-08
verified-by: Juan David
---

# IA ennemie

> **Reverse-documented from implementation**, puis étendu : généré par `/design-system` (rétro-documentation) à partir de
> `enemy_base.gd`, `enemy.gd` (Faucheur), `enemy_ranged.gd` (Tireur) et `projectile.gd`, le 2026-11-08, complété par les
> décisions de l'auteur du même jour (cible par menace, 4 types au MVP, Élites avec un affixe, pas de jetons d'attaque).
> Quand ce document et le code ne sont pas d'accord, ne pas supposer que le document est l'exigence.

> **Status**: Approved
> **Author**: Juan David + Claude (mode lean)
> **Last Updated**: 2026-11-08
> **Last Verified**: 2026-11-08
> **Implements Pillar**: Pilier 1 — Facile à prendre en main, difficile à maîtriser (télégraphes lisibles, contres
> précis) ; Pilier 4 — Le skill décide

## Summary

L'IA ennemie fait vivre les monstres de l'arène : chaque type a un rôle clair, **prévient toujours avant de frapper**
(préparation visible) et offre au moins un contre de maîtrise (esquive au dash, interruption au finisher, renvoi, contournement).
MVP : 4 types (Faucheur, Tireur, Tank, Pétard) + des Élites plus gros avec **un affixe aléatoire**. En coop,
chaque ennemi choisit sa cible par une **menace simple** (le plus proche, avec un bonus pour qui l'a frappé). Tourne
uniquement sur le serveur.

## Overview

Chaque ennemi suit le même squelette (base commune) : *Apparition → déplacement propre au type → Préparation → Active →
Récupération*, avec *Étourdi* et *Mort* possibles à tout moment. Le type ne remplit que deux choses : comment il se place,
et quelle attaque il prépare. Les attaques passent par l'interface de Combat & dégâts (phases, zone active, types de
dégâts). Les valeurs sont dans `assets/data/enemies.json`. La composition et la montée en puissance par vague sont du
ressort de Vagues & apparitions (11).

## Player Fantasy

« Je lis le combat. » Le joueur voit un Faucheur rougir et gonfler, sait qu'il va bondir, l'esquive au dernier moment ou
le coupe net d'un finisher. Il renvoie l'orbe d'un Tireur dans un groupe, contourne un Tank pour le frapper dans le
dos, envoie un Pétard exploser chez ses copains. Quand il encaisse, il sait ce qu'il a raté.

## Detailed Design

### Core Rules

1. **Base commune.** Tous les ennemis partagent : PV, déplacement au sol avec gravité, recul, clignotement blanc à
   l'impact, barre de vie, chiffres de dégâts, gemme d'XP à la mort, petit « pop » d'apparition (0,3 s, sans attaque).
2. **Télégraphe obligatoire.** Toute attaque passe par une **Préparation visible** (couleur, gonflement, son) d'au moins
   `min_telegraph = 0,4 s` (24 ticks), quels que soient les affixes, mutateurs ou variations.
3. **Une zone active, un coup par cible.** Pendant la phase *Active*, la zone de frappe balaie sa trajectoire ; elle touche
   chaque héros **au plus une fois** par attaque. Le dash (invulnérabilité) la traverse.
4. **Cible par menace** (F1) : en solo, le héros ; en coop, le héros au plus petit score « distance − bonus de menace ».
   Un héros *Mort* ou en *Réapparition* n'est jamais ciblé. Changement de cible limité (hystérésis) pour éviter les
   allers-retours. **Boss et Élites** (décision de Juan David du 2026-11-22, GDD Multijoueur PVE B4) : la menace compte
   aussi les **dégâts infligés récemment** (« qui l'attire le plus ») ; la garde de Brèche est prioritaire ; un boss ne
   change pas de cible entre le début de sa préparation et la fin de son attaque.
5. **Perception.** Les ennemis connaissent toujours la position des héros (arène fermée). Les tireurs ne tirent que s'ils
   ont une **ligne de vue** ; sinon ils se repositionnent.
6. **Pas de jetons d'attaque** (choix de l'auteur) : tout ennemi attaque dès qu'il peut. Pour garder la lisibilité :
   préparations **désynchronisées** par une petite variation à graine (F2) et **séparation** entre ennemis (ils ne se
   superposent pas, distance mini 1,2 m entre centres).
7. **Interruption** (Combat F7) : une Préparation est annulée si `K × (1 − kr) ≥ 10` et que l'ennemi n'est pas Élite →
   *Récupération*. Les coups normaux n'interrompent pas.
8. **Élites.** Taille ×1,6, PV ×5, dégâts ×1,5, XP ×8, `kr` = 0,7, jamais interrompus, **plus un affixe** (F3) visible au-dessus
   de la barre de vie. Le choix d'un Élite et de son affixe se fait à l'apparition (flux `spawns`, Vagues).
9. **Hasard déterministe.** Toutes les variations (sens de contournement, délais, dispersion) tirent dans le flux
   `enemy_ai`, dans l'ordre (tick, identifiant d'apparition). Aucun `randf()` global.
10. **Autorité serveur.** L'IA ne tourne que sur le serveur. Les clients reçoivent l'état et le tick de début de chaque
    phase, pour afficher les préparations au même moment chez tout le monde.
11. **Rythme de pensée.** La décision (choix de cible, changement d'état) tourne à 20 Hz (tous les 3 ticks, répartis
    entre les ennemis) ; le mouvement et les zones actives tournent à 60 Hz.

### Les types du biome 1 (4 du MVP + le Fissureur + le Soigneur + le Volant)

| Type | Rôle | Comportement | Attaque (préparation → active → récupération) | Contre de maîtrise |
|---|---|---|---|---|
| **Faucheur** (existe) | Corps à corps de base | Poursuit, s'arrête à 1,2 m | Rougit et gonfle 0,55 s → bond à 14 m/s pendant 0,2 s, 15 phys. → 0,7 s | Dash au moment du bond ; finisher pendant la préparation |
| **Tireur** (existe) | Tireur | Reste entre 7 et 12 m, tourne autour du héros | S'illumine en vert 0,6 s → orbe lent (11 m/s, 4 s), 10 faille → 0,4 s ; tir toutes les 2,4 s (±20 %) | Se décaler ; traverser au dash ; **renvoyer** l'orbe d'un coup (×1,8 vitesse, ×2 dégâts sur les ennemis) |
| **Tank** (nouveau) | Tank à bouclier | Avance lentement face au héros ; bouclier frontal (120°) qui réduit de 80 % les dégâts venant de face | Lève le bouclier 0,8 s → coup de bouclier en cône 90°, 2,2 m, 20 phys., gros recul → **1,0 s dos exposé** | Le contourner ; frapper pendant la récupération ; la **lame boomerang au retour** le touche dans le dos |
| **Pétard** (nouveau) | Kamikaze | Fonce (6 m/s) ; à 2,5 m, s'arrête et allume sa mèche | Clignote de plus en plus vite 1,0 s → explosion 3 m, 30 feu, touche **héros et ennemis** → meurt | Le tuer avant la mèche (12 PV) ; s'éloigner au dash ; le **repousser** au finisher dans un groupe d'ennemis |
| **Fissureur** (2026-12-11, rôle validé par Juan David) | Contrôleur de zone (feu), fouisseur | Bête de roche basse et large ; lent (2,4 m/s), reste entre 4,5 et 8 m, tourne autour du héros | S'enfonce dans le sol 0,8 s → sous terre, caché et intouchable, file vers le héros (5,5 m/s) ; toutes les 0,85 s, fissure annoncée 0,75 s (couloir orange 4 × 1,6 m) là où il va frapper, devant lui → la fissure s'ouvre (0,2 s), 16 feu une fois par zone, brûle 1,4 s (6 feu/s, doux) ; 3 zones (Élite : 4) → ressort et reste vulnérable 1,3 s | Sortir de la zone annoncée ou la traverser au dash ; le frapper à sa sortie (55 PV, 20 armure) |
| **Soigneur** (2026-12-16, demandé au questionnaire du 13) | Soutien, cible prioritaire | Grand et fin : orgue à vapeur ambulant, tuyaux de cuivre en éventail dans le dos, crosse à lanterne (2026-12-31) ; se tient 3 m derrière le centre de ses alliés proches, côté opposé au héros ; seul, à 10 m ; fuit sous 5,5 m (×1,15) | Toutes les 4 s (±10 %), s'il voit un allié blessé à 7 m : immobile 0,9 s, lanterne, colonne de lumière et filaments vers ses cibles → impulsion : jusqu'à 3 alliés regagnent 15 % de leurs PV max → 0,7 s. **Aucune attaque** | Plonger sur lui (16 PV, 0 armure) ; un coup puissant pendant sa préparation l'interrompt : aucun soin |
| **Volant** (2026-12-17, demandé au questionnaire du 13) | Piqueur aérien (corps à corps) | Créature ailée compacte, très grande envergure ; vole à 1,4 m au-dessus du sol (5 m/s), survole la horde et les obstacles bas, tourne autour du héros à 6,5 m | Toutes les 3,6 s (±15 %), si le héros est entre 3 et 10 m : se cabre 0,85 s (monte de 0,5 m, ailes dressées, yeux et veines rouges, ligne rouge en l'air vers le buste du héros ; visée figée 0,25 s avant) → piqué en ligne droite à 17 m/s vers le point visé (au plus 10 m), 14 phys., recul 7, un coup par héros → **1,3 s posé au sol** (dégâts reçus ×1,25) puis 0,6 s de remontée | Esquiver de côté ou au dash pendant les 0,25 s de visée figée ; le punir au sol ; un coup puissant pendant le cabrage l'abat au sol sans piqué |

**Lecture des fissures du Fissureur (2026-12-13, chantier 5 de l'audit du 12)** : pendant l'annonce, toute la bande
de 4 × 1,6 m s'assombrit et se fêle depuis le bout arrière, avec un bord net cassé (couloir de télégraphe à 0,08
d'opacité en plus). À l'éruption, une crevasse brisée s'ouvre au fil du front : lave au fond (cœur jaune-orangé,
rouge sombre contre les parois, croûte sombre qui gagne en refroidissant), plaques du sol soulevées par leur bord
intérieur des deux côtés, éclats de roche chauds, lueurs. Tout retombe et s'efface sur le dernier cinquième de la
brûlure. Visuel seulement (`src/vfx/fissure_fx.gd`, `enemies.json > fissureur > fissure_look`) : zones, timings et
dégâts inchangés.

**Soigneur — règles du soin (2026-12-16, décisions de la tâche de nuit, à valider par Juan David)** :
- **Cibles** : ennemis vivants à `heal_radius` (7 m, Élite Soigneur ×1,3) blessés d'au moins 5 % de leurs PV max ;
  jamais lui-même, jamais un boss, jamais un ennemi caché ou intouchable (Fissureur sous terre). Les plus blessés
  d'abord (part de PV manquante), puis le plus proche, puis la position : choix sans hasard. Au plus 3 (Élite : 4).
  Les cibles sont retenues au début de la préparation et revérifiées à l'impulsion (morte, partie : ignorée).
- **Montant** (F6) : `soin = min(f × PVmax, PVmax − PV, c × PVmax − reçu)` avec f = 0,15 (×0,5 sur une cible
  Élite : ses PV sont ×5), c = 0,6 (plafond cumulé par cible, tous Soigneurs confondus), `reçu` = PV déjà rendus à
  cette cible. Exemple : Faucheur de vague 10 (≈ 195 PV) à 40 % → +29 PV ; il ne regagnera jamais plus de 117 PV.
  Un Soigneur peut soigner un autre Soigneur (même plafond) : deux Soigneurs ne se rendent pas immortels.
- **Lecture** : couleur du soin **nacre** `#E8FFF6` (blanc à peine teinté de menthe, saturation 9 %). Toutes les
  couleurs de danger et de récompense sont saturées (rouge, vert acide, orange, bleu, violet, or) et le turquoise de
  l'énergie du Fantassin `#40F2D9` est à 74 % de saturation : la nacre se lit comme « lumière », pas comme une menace.
  Doublon de forme (daltonisme) : la colonne verticale au-dessus de la lanterne et les filaments tendus vers les
  corps. Aucun cercle ni disque au sol ; à l'impulsion, des lueurs montent sur chaque corps soigné.
- **Autorité** : le soin est décidé et appliqué par l'hôte (`enemy_base.gd > receive_heal`), la vie arrive chez
  l'invité par l'instantané ; les filaments de l'invité visent les alliés que la même règle désigne chez lui (ADR-0005).
- **Vagues** : débloqué à la vague 7, poids 1, part max 0,12 du budget (coût 2) : 1 Soigneur par vague normale en
  solo jusqu'à la vague ~17, 2 au-delà ; plus en coop (le budget grandit avec les héros). Il peut être Élite (affixes
  comme les autres ; Incendiaire : sol en feu à chaque impulsion).

**Volant — règles (2026-12-17, décisions de la tâche de nuit, à valider par Juan David)** :
- **Touchable partout, à hauteur de lame.** En vol, sa racine est à `fly_height` (1,4 m) au-dessus du sol et sa forme
  de collision (capsule couchée dans l'axe des ailes, 0,45 m de rayon, qui suit son cap) couvre 1,4 à 2,3 m. Les
  requêtes des 4 kits l'atteignent sans changer la caméra : secteur de mêlée (jusqu'à 2,2 m), zones (2,4 m), capsules
  de ruée et projectiles à hauteur de buste (0,9 m + rayon ≥ 0,72 m ; les tirs à tête chercheuse visent la racine
  + 0,65 m). Ce qui le protège est la distance de l'orbite (hors de portée de mêlée sans dash), pas l'altitude.
  Option écartée : « touchable seulement par les projectiles en vol » — injuste pour Brèche et le Fantassin, qui
  n'auraient qu'une fenêtre de 1,3 s par cycle.
- **Vol** : vitesse verticale = (altitude voulue − altitude) × `climb_gain` (4/s), bornée à 5 m/s en montée et 9 m/s
  en descente ; altitude mesurée par un rayon vers le sol (au-dessus d'une caisse de 1 m, il vole à 2,4 m ; au-dessus
  du vide, il garde la dernière hauteur). Les murs de l'arène (collision haute) l'arrêtent ; son orbite reste à 21 m
  du centre au plus (`leash_radius`). Son masque de collision ne voit que le décor ; les ennemis au sol posent une
  exception de collision avec lui (ils passent dessous) ; séparation entre volants seulement (2,2 m).
- **Étapes** (déduites de la phase commune, aucune phase nouvelle) : MOVE = orbite, WINDUP = cabrage, ACTIVE = piqué,
  RECOVER = au sol pendant `ground_time` puis remontée pendant `climb_time`, ÉTOURDI = il tombe au sol. Seul le piqué
  blesse (capsule balayée au centre du corps, rayon 0,75 m).
- **Lisibilité** : rouge du corps à corps `#E0331F` (le piqué est un coup de mêlée). Doublon de forme : la ligne de
  piqué est un fuseau EN L'AIR du corps au buste du héros (jamais au sol), le cabrage et les ailes dressées, puis une
  traînée et les ailes repliées pendant le piqué. Emplacement au sol : la vraie ombre portée de ses ailes (la tache
  d'ombre dessinée a été refusée le 2026-12-14) et ses serres pendantes. Aucun cercle ni éclair au sol ; à l'impact,
  poussière et éclats qui jaillissent.
- **Autorité** : position (Y comprise : l'instantané quantifie y sur 16 bits) et dégâts décidés par l'hôte ; l'invité
  reçoit la phase et rejoue les poses, la ligne (vers le héros le plus proche chez lui) et la traînée (ADR-0005).
- **Vagues** : débloqué à la vague 8, poids 1, part max 0,12 du budget (coût 2) : 1 à 2 Volants par vague en solo.
  Élite : préparation ×1,15, rayon du piqué ×1,3, temps au sol ×0,75 (jamais interrompu, règle 8).

Précisions : un Pétard tué **pendant** sa mèche explose immédiatement à sa position ; tué avant, il n'explose pas. Le
bouclier du Tank ne bloque pas le dos ni les dégâts de zone (explosions, sol en feu).

### Affixes d'Élite (1 tiré parmi 4)

| Affixe | Effet | Lisibilité |
|---|---|---|
| **Rapide** | Vitesse ×1,35 ; préparations ×0,85 (jamais sous 0,4 s) | Traînée de vitesse |
| **Blindé** | +50 armure (≈ −33 % dégâts physiques) | Plaques métalliques, chiffres de dégâts gris |
| **Incendiaire** | Chaque attaque laisse un sol en feu (1,5 m, 3 s, 6 feu/s) | Sol orange marqué 0,3 s avant d'être actif |
| **Instable** | À sa mort, explosion de foudre (3,5 m, 25 foudre) après 0,8 s | Cercle bleu au sol pendant 0,8 s |

### States and Transitions

| État | Entrée | Sortie |
|---|---|---|
| *Apparition* | créé par Vagues | 0,3 s → *Déplacement* |
| *Déplacement* | poursuite / positionnement selon le type | condition d'attaque (portée, recharge, ligne de vue) → *Préparation* |
| *Préparation* | télégraphe visible | fin du délai → *Active* ; interruption → *Récupération* |
| *Active* | zone de frappe ou tir | fin de la fenêtre → *Récupération* (Pétard → *Mort*) |
| *Récupération* | ennemi vulnérable, immobile ou presque | fin du délai → *Déplacement* |
| *Étourdi* | effet de Combat | fin de l'effet → *Déplacement* |
| *Mort* | PV ≤ 0 | gemme d'XP, `died` émis, disparition en 0,25 s |

### Interactions with Other Systems

| Système | Ce qui passe | Sens |
|---|---|---|
| Combat & dégâts (5) | Attaques par phases et zones actives ; reçoit dégâts, recul, interruption, renvoi | ↔ |
| Stats & modificateurs (4) | PV, vitesse, dégâts, armure, résistances par type, `kr` de chaque type | Stats → IA |
| Hasard à graine (2) | Flux `enemy_ai` (variations) ; affixe tiré dans `spawns` | Hasard → IA |
| Vagues & apparitions (11) | Type, Élite, affixe, multiplicateur de PV par vague, point d'apparition | Vagues → IA |
| XP & niveaux (7) | Valeur de gemme par type ; gemme créée à la mort | IA → XP |
| Gestion de partie (6) | Liste des héros ciblables (vivants) ; rage du boss ne concerne pas les ennemis normaux | Partie → IA |
| Objets & raretés (8) | Événements `killed`, `interrupted`, `projectile_reflected` lus par les effets d'objets | IA → Objets |
| Feedback (24), Sons (28) | Télégraphes, impacts, morts | IA → Présentation |
| Réseau (22) | État et tick de début de chaque phase | Serveur → Clients |

## Formulas

**F1 — Choix de cible (coop)** : pour chaque héros *i* ciblable, `s_i = d_i − 6 × h_i`, où `d_i` est la distance au sol (m)
et `h_i = 1` si ce héros a infligé des dégâts à cet ennemi dans les **3 dernières secondes** (sinon 0). La cible est le plus
petit `s_i` ; égalité → plus petit emplacement. On ne change de cible que si `s_nouveau < s_actuel − 2` **et** que le dernier
changement date d'au moins **2 s**, sauf si la cible actuelle n'est plus ciblable.
*Exemple* : A à 5 m, B à 9 m qui vient de frapper → `s_A = 5`, `s_B = 3` → l'ennemi se tourne vers B.

**F1 bis — Menace par les dégâts (boss et Élites, code 2026-11-22)** : chaque coup ajoute ses dégâts `x` à la menace du héros,
`T_i ← T_i × 0,5^(Δt / demi-vie) + x` (fenêtre glissante). Score : `s_i = d_i − 6 × h_i − D × T_i / max_j T_j`, avec
`D = 10 m` et une demi-vie de 4 s pour les boss (`bosses.json > targeting`), `D = 6 m` et 3 s pour les Élites
(`enemies.json > elite.targeting`), `D = 0` pour les ennemis normaux (règle F1 d'origine). Hystérésis des boss : 3 m et
3 s. **Provocation** (GDD Multijoueur PVE S1) : un héros en garde à moins de 8 m est prioritaire sur tous les autres et
la prend tout de suite. **Verrou d'attaque** des boss (`lock_states` : préparation et attaque) : pas de nouveau choix
tant que l'attaque dure, sauf si la cible n'est plus ciblable.
*Exemple (boss)* : A à 3 m frappe pour 10 par coup, B à 6 m pour 100 → `s_A = 3 − 6 − 1 = −4`, `s_B = 6 − 6 − 10 = −10` :
écart 6 m > 3 m → le boss passe à B dès la fin de son attaque (et 3 s après son dernier changement). Si B ne fait que
20 % de plus que A, l'écart reste sous 3 m : pas de changement.

**F2 — Durée de préparation** : `prep = max(base × m_affixe × (1 + u), 0,4 s)`, avec `u` tiré uniformément dans
[−0,15 ; +0,15] (flux `enemy_ai`) à chaque attaque, `m_affixe = 0,85` pour Rapide (sinon 1). Arrondi au tick.
*Exemple* : Faucheur Élite Rapide, base 0,55 × 1,4 (Élite) = 0,77 s → × 0,85 = 0,65 s → entre 0,56 et 0,75 s.

**F3 — Élite** : `PV = PV_type × mult_vague × 5`, `dégâts × 1,5`, `XP × 8`, `kr = 0,7`, taille × 1,6 ; modifs propres au
Faucheur Élite (existantes) : préparation ×1,4, portée de déclenchement ×1,4, zone ×1,6, bond ×1,1, vitesse ×0,85.
Affixe : `pick` uniforme parmi les 4 dans le flux `spawns`.

**F4 — Bouclier du Tank** : un dégât est « de face » si l'angle entre l'avant du Tank et la direction vers la source
est ≤ 60°. Dégât de face, non-zone : `D × 0,2` ; sinon `D` (puis résistances et armure normales, Combat F1).

**F5 — Explosion (Pétard, Instable)** : dégâts pleins dans le rayon, sans atténuation ; l'explosion du Pétard touche aussi
les ennemis (dégâts ×1). Les dégâts aux ennemis comptent comme infligés par le héros qui a tué le Pétard pendant sa mèche
ou l'a repoussé dans les 2 dernières secondes (pour les effets d'objets et les stats).

**F6 — Soin du Soigneur** : `soin = max(0, min(f × M × e, M − H, c × M − R))`, M = PV max de la cible, H = ses PV,
R = PV déjà reçus des Soigneurs, f = `heal_fraction` (0,15 ; plage sûre 0,08 – 0,25), e = `elite_target_mult` (0,5)
si la cible est Élite sinon 1, c = `heal_cap_fraction` (0,6 ; 0,3 – 1,0). Exemple : M = 100, H = 10, R = 50 → 10.

**F7 — Piqué du Volant** : fin `E = A` si `|A − S|xz ≤ Dmax`, sinon `E = S + (A − S)xz × Dmax / |A − S|xz` (hauteur
de A gardée) ; durée `T = max(|E − S| / v, Tmin)`, vitesse constante `(E − S) / T`. S = position au départ du piqué,
A = pieds du héros figés `aim_lock` s avant, Dmax = `dive_max_distance` (10 m ; 8 – 12), v = `dive_speed` (17 m/s ;
12 – 22), Tmin = `dive_min_time` (0,2 s). Exemple : S à 6,5 m et 1,9 m de haut → |E − S| ≈ 6,8 m → T ≈ 0,4 s.
Vitesse verticale hors piqué : `vy = clamp((sol + h − y) × g, −9, 5)`, h = 1,4 (orbite, remontée), 1,9 (cabrage), 0
(au sol, étourdi), g = `climb_gain` (4/s ; 2 – 8). Dégâts reçus au sol : × `grounded_damage_mult` (1,25 ; 1 – 1,5).

### Valeurs de base (`assets/data/enemies.json`, avant multiplicateur de vague)

| Type | PV | Vitesse (m/s) | Dégâts | Armure | Résistances notables | `kr` | XP |
|---|---|---|---|---|---|---|---|
| Faucheur | 30 | 4,0 | 15 phys. | 0 | feu −20 % | 0 | 1 |
| Tireur | 20 | 3,5 | 10 faille | 0 | foudre −25 % | 0 | 1 |
| Tank | 70 | 2,8 | 20 phys. | 40 | physique +25 % | 0,5 | 3 |
| Pétard | 12 | 6,0 | 30 feu | 0 | feu +50 % | 0 | 1 |
| Fissureur | 55 | 2,4 | 16 feu par zone (+ 6/s brûlure) | 20 | feu +50 %, givre −25 % | 0,4 | 4 |
| Soigneur | 16 | 3,6 | aucun (soigne 15 % des PV max, 3 alliés, toutes les 4 s) | 0 | faille −20 % | 0 | 3 |
| Volant | 22 | 5,0 (vol) | 14 phys. (piqué) | 0 | foudre −25 % | 0 | 3 |

## Edge Cases

- **Aucun héros ciblable** (tous morts / en réapparition) : les ennemis reviennent vers le centre de l'arène et
  n'attaquent pas ; ils reprennent au retour d'un héros.
- **Héros invulnérable à l'apparition** : il reste ciblable (pas de « camping »), mais ne prend pas de dégâts.
- **Tireur bloqué sans ligne de vue** pendant 3 s : il se déplace vers le point le plus proche qui a une ligne de vue.
- **Ennemi poussé hors de l'arène** (sous le sol) : tué sans gemme au bout de 1 s sous la limite.
- **Pétard qui explose sur un Pétard** : réaction en chaîne autorisée, chaque explosion au tick suivant (pas de boucle dans un tick).
- **Interruption d'un Élite** : jamais (règle 8), même avec un recul énorme.
- **Orbe renvoyé sur le Tireur qui l'a tiré** : autorisé, ×2 dégâts.
- **Soigneur sans allié blessé** : il ne prépare rien et attend en retrait (la recharge reste prête) ; sans héros, il
  revient au centre comme les autres. Fuite contre le bord : au-delà de 16 m du centre il longe le bord au lieu de
  sortir. Allié mort ou sorti du rayon pendant la préparation : ignoré à l'impulsion (les autres sont soignés).
- **Volant** : héros sorti de 3 – 10 m → pas de piqué, il continue d'orbiter ; héros qui dashe pendant les 0,25 s de
  visée figée → le piqué finit au point visé, sans dégât, et il reste au sol (punissable) ; héros mort ou sans cible
  pendant le cabrage → il tombe au sol comme interrompu ; piqué contre un mur → il s'arrête au mur et se pose ;
  projeté contre un mur et étourdi en vol → il tombe (au-dessus du vide de la Fonderie : chute hors de l'arène, mort
  sans gemme) ; cabrage d'un Élite : jamais interrompu ; un Soigneur peut le soigner ; plusieurs volants s'écartent
  entre eux (2,2 m) mais jamais des ennemis au sol qu'ils survolent.
- **Trop d'ennemis** : au-delà de 60 ennemis vivants, Vagues retarde les apparitions (budget de performance).
- **Écarts avec le code actuel** : un seul joueur (`get_first_node_in_group("player")`) ; le bond touche par distance,
  pas par zone balayée ; dégâts infligés par `take_hit` sans le pipeline de Combat (types, armure) ; `randf()` global dans
  le Tireur ; pas de ligne de vue ; pas de séparation ; Élites sans affixe ; valeurs dans les scripts, pas dans le JSON ;
  Tank et Pétard à créer.

## Dependencies

**Amont (GDD écrits)** : Combat & dégâts (5), Stats & modificateurs (4), Hasard à graine (2), Données d'équilibrage (1),
Gestion de partie (6).
**Aval** : Vagues & apparitions (11), Boss scriptés (12, réutilise le squelette), XP (7, valeurs), Feedback (24), Sons (28),
Réseau (22) — provisoires.

**Interface proposée (provisoire, à figer par ADR)** : `EnemyBase` (`_setup()`, `_choose_attack()`, `_move(delta)`,
`state`, `phase_start_tick`) ; `TargetSelector.pick(enemy, heroes)` ; `EnemyAttack` (ressource : préparation, active,
récupération, zone, dégâts, type) ; signaux `died(enemy, killer)`, `phase_changed(state, tick)`.

## Tuning Knobs

| Réglage | Valeur | Plage sûre | Effet |
|---|---|---|---|
| `min_telegraph` | 0,4 s | 0,3 – 0,6 | Lisibilité minimale |
| Variation de préparation `u` | ±15 % | 0 – 25 % | Désynchronisation des attaques |
| Bonus de menace / durée | 6 m / 3 s | 3 – 10 / 2 – 5 | « Celui qui frappe attire » |
| Hystérésis de cible | 2 m / 2 s (boss 3 m / 3 s) | 1 – 4 / 1 – 4 | Stabilité des cibles |
| Menace par les dégâts (F1 bis) | boss 10 m, demi-vie 4 s ; Élites 6 m, 3 s ; normaux 0 | 6 – 14 / 2 – 6 s | « Qui l'attire le plus » en coop |
| Verrou d'attaque des boss | préparation + attaque (`bosses.json > targeting.lock_states`) | — | Cible lisible pendant une attaque |
| Distance de séparation | 1,2 m | 0,8 – 1,6 | Lisibilité des groupes |
| Bouclier du Tank | 80 %, 120° | 50 – 90 %, 90 – 150° | Importance du contournement |
| Mèche du Pétard | 1,0 s | 0,7 – 1,4 | Temps pour réagir |
| Multiplicateurs d'Élite | ×5 / ×1,5 / ×8 | — | Menace et récompense |
| Plafond d'ennemis vivants | 60 | 40 – 100 | Performance |
| Soin du Soigneur (part, plafond, rayon, cadence) | 15 % / 60 % / 7 m / 4 s | 8 – 25 % / 30 – 100 % / 5 – 10 m / 3 – 6 s | Usure des combats sans plonger sur lui |
| Fuite du Soigneur (distance, vitesse) | 5,5 m / ×1,15 | 4 – 8 m / ×1 – 1,4 | Coût de la plongée sur lui |
| Volant : altitude, rayon d'orbite | 1,4 m / 6,5 m | 1,0 – 1,8 m / 5 – 9 m | Au-delà de 1,8 m, les ruées (0,9 m + 0,72) ne l'atteignent plus |
| Volant : cabrage, visée figée, recharge | 0,85 s / 0,25 s / 3,6 s | 0,6 – 1,2 / 0,15 – 0,4 / 2,5 – 5 s | Lisibilité et fréquence des piqués |
| Volant : piqué (vitesse, portée, dégâts) | 17 m/s / 10 m / 14 | 12 – 22 / 8 – 12 / 10 – 20 | Danger d'un piqué raté par le joueur |
| Volant : fenêtre au sol, bonus de dégâts | 1,3 s / ×1,25 | 0,8 – 2 s / ×1 – 1,5 | Récompense de l'esquive |

## Visual/Audio Requirements

- Chaque type a une **silhouette** reconnaissable de loin (Tank large avec bouclier, Pétard petit et rond avec mèche).
- Couleur de télégraphe par famille : rouge (corps à corps), vert (tir), orange (feu, explosion), bleu (foudre).
- Chaque préparation a un son court, distinct par type, audible même dans le chaos.
- Affixe d'Élite : icône + nom au-dessus de la barre de vie.

## Game Feel

Les préparations doivent rester lisibles même quand 20 ennemis sont à l'écran : c'est la condition de « hard to master ».
L'interruption au finisher et le renvoi d'orbe doivent donner un retour fort (arrêt bref, son satisfaisant). Le Pétard
repoussé dans un groupe est un moment « troll » à rendre jouissif.

## UI Requirements

- Barre de vie au-dessus de chaque ennemi (existe) ; affixe d'Élite au-dessus.
- Aucun indicateur de cible au MVP ; à l'étude pour la coop (savoir qui un Élite vise).

## Cross-References

`design/gdd/combat-et-degats.md` (phases, F1, F7, renvoi), `design/gdd/stats-et-modificateurs.md` (résistances, armure),
`design/gdd/hasard-a-graine.md` (`enemy_ai`, `spawns`), `design/gdd/xp-et-niveaux.md` (valeurs de gemme),
`design/gdd/gestion-de-partie.md` (héros ciblables).

## Acceptance Criteria

*Rédigés en mode lean. Tests dans `tests/unit/enemies/` et `tests/integration/enemies/`.*

| # | Couvre | Critère (**Étant donné** / **Quand** / **Alors**) | Type de test |
|---|---|---|---|
| CA-01 | R2, F2 | **Étant donné** 1 000 préparations de chaque type, avec et sans Rapide, **quand** on mesure leur durée, **alors** aucune n'est sous 24 ticks et toutes restent dans base × (1 ± 0,15). | Logique — `test_telegraph.gd` |
| CA-02 | R3 | **Étant donné** un Faucheur qui bondit à travers un héros, **quand** la phase Active se termine, **alors** le héros a reçu exactement 1 coup ; s'il dashe pendant le bond, 0. | Intégration — `test_melee_hit_once.gd` |
| CA-03 | R7 | **Étant donné** un Faucheur en préparation, **quand** il reçoit un finisher (K = 12), **alors** il passe en Récupération ; un coup 1 ou 2 ne l'interrompt pas ; un Élite n'est jamais interrompu. | Logique — `test_enemy_interrupt.gd` |
| CA-04 | F1 | **Étant donné** A à 5 m et B à 9 m qui a frappé l'ennemi il y a 1 s, **quand** la cible est choisie, **alors** c'est B ; 1 s plus tard A frappe aussi → la cible ne change pas avant 2 s. | Logique — `test_target_threat.gd` |
| CA-04 bis | F1 bis | **Étant donné** un boss qui vise A (3 m, 10 dégâts par coup) et B à 6 m qui en inflige 100, **quand** 6 s passent, **alors** il vise B ; à dégâts proches (+20 %), il garde A sans osciller ; une Brèche en garde à moins de 8 m passe devant tout de suite ; pendant une préparation, la cible ne change pas. | Logique + intégration — `tests/unit/enemies/target_threat_damage_test.gd`, `tests/integration/bosses/boss_threat_targeting_test.gd` |
| CA-05 | R4 | **Étant donné** la cible en *Réapparition*, **quand** l'ennemi pense, **alors** il change de cible immédiatement ; sans héros ciblable, il revient au centre sans attaquer. | Logique — `test_target_valid.gd` |
| CA-06 | R5 | **Étant donné** un Tireur sans ligne de vue, **quand** sa recharge est prête, **alors** il ne tire pas et se repositionne ; avec ligne de vue, il tire. | Intégration — `test_spitter_los.gd` |
| CA-07 | Tireur | **Étant donné** un orbe renvoyé, **quand** il touche un ennemi, **alors** dégâts ×2 et vitesse ×1,8 ; il ne touche plus aucun héros. | Logique — `test_reflect.gd` |
| CA-08 | F4 | **Étant donné** un Tank, **quand** il reçoit 10 dégâts de face, de dos, puis par une explosion de face, **alors** il subit 2, 10 et 10 (avant armure et résistances). | Logique — `test_tank_shield.gd` |
| CA-09 | Pétard, F5 | **Étant donné** un Pétard, **quand** il est tué avant sa mèche, **alors** pas d'explosion ; tué pendant, explosion immédiate qui touche héros et ennemis à 3 m (30 feu) et crédite le tueur. | Logique — `test_petard.gd` |
| CA-10 | R8, F3 | **Étant donné** un Faucheur Élite à la vague 1, **quand** il apparaît, **alors** 150 PV, 22,5 dégâts, 8 XP, taille ×1,6 et exactement 1 affixe affiché. | Logique — `test_elite.gd` |
| CA-11 | Affixes | **Étant donné** un Élite Incendiaire puis Instable, **quand** il attaque puis meurt, **alors** un sol en feu de 3 s apparaît (marqué 0,3 s avant) ; l'explosion de foudre arrive 0,8 s après le cercle bleu. | Intégration — `test_affixes.gd` |
| CA-12 | R9 | **Étant donné** la même graine, **quand** on rejoue 3 vagues avec les mêmes entrées, **alors** les décisions de l'IA (cibles, délais, sens de contournement, affixes) sont identiques ; le lint ne trouve aucun `randf()` dans `src/gameplay/enemies/`. | Intégration — `test_ai_determinism.gd` |
| CA-13 | R6 | **Étant donné** 20 Faucheurs autour d'un héros, **quand** ils poursuivent, **alors** aucune paire de centres n'est à moins de 1,2 m (tolérance 0,1 m) après 1 s. | Intégration — `test_separation.gd` |
| CA-15 | Soigneur, F6 | **Étant donné** un Soigneur et un allié à 50 % de PV à 3 m, **quand** l'impulsion part, **alors** l'allié gagne 15 % de ses PV max, jamais au-delà du max ni du plafond 60 % ; jamais lui-même ni un boss ; une préparation interrompue ne soigne pas ; la cadence suit `heal_interval` ; il fuit un héros à 3 m. | Logique + intégration — `tests/unit/enemies/soigneur_test.gd`, `tests/integration/enemies/soigneur_heal_test.gd` |
| CA-16 | Volant, F7 | **Étant donné** un Volant en vol, **quand** 1,5 s passent, **alors** sa racine est à 1,4 m (±0,15) du sol (2,4 m au-dessus d'une caisse de 1 m) ; **quand** sa recharge finit, **alors** il passe par cabrage → piqué → au sol (altitude < 0,25 m) → remontée → orbite ; le héros reçoit exactement 1 coup, seulement pendant le piqué ; en vol il est trouvé par un secteur de mêlée, un disque de zone et une capsule à 0,9 m de rayon 0,72 ; au sol il subit ×1,25 ; un cabrage interrompu le pose sans dégât ; les ennemis au sol ont une exception de collision avec lui ; à graine égale, même vol ; aucun anneau ni disque, la ligne reste au-dessus de 0,4 m. | Logique + intégration — `tests/unit/enemies/volant_test.gd`, `tests/integration/enemies/volant_dive_test.gd` |
| CA-14 | R11, perf | **Étant donné** 60 ennemis vivants, **quand** on mesure 600 ticks, **alors** l'IA coûte en moyenne < 2 ms par tick sur la machine cible. | Intégration — mesure de performance |

**Classement** : 8 **Logique** et 6 **Intégration**, tous bloquants pour le MVP. Silhouettes, couleurs et sons des
télégraphes : captures et test de jeu.

## Historique des réglages de `assets/data/enemies.json` (2026-12-10, audit AAA constat 25)

Les champs `_doc` / `_<clé>` de ce fichier ne gardent qu'une ligne par réglage (ce que c'est, l'unité, le sens). Le texte long d'avant, qui mêlait explication et historique des audits, est conservé ici tel quel, à raison d'une entrée par champ (chemin dans le JSON, puis l'ancien texte). Aucune valeur de réglage n'a changé.

- **`enemies.json` `ai/_doc_skirt`** : Contournement des obstacles bas (chantier arène 2026-11-14) : après avoir buté contre un socle ou un fût, l'ennemi longe sa face pendant skirt_memory_ticks ticks (60 par seconde) avant de repartir droit sur sa cible. Seuls les obstacles plus bas que skirt_max_height (m) sont longés : face à un grand mur, chaque type garde son comportement.
- **`enemies.json` `ai/_doc_wall_slam`** : Projection contre le décor (idée retenue du 2026-12-02, enemy_base.gd > _check_wall_slam, enemy_rules.gd > wall_slam_*) : un coup de héros dont le recul après résistance atteint min_knockback m/s arme l'ennemi ; s'il heurte un mur ou un obstacle du décor (StaticBody3D, |normale.y| ≤ max_normal_y) avec au moins min_impact_speed m/s de recul dans la face, il est étourdi stun_s s (Élite : elite_stun_s). Pas de dégât bonus (GDD Combat, cas limites). Ni les boss ni le Pétard mèche allumée. Le recul retombe de 30 m/s² : à 14 m/s (finisher du Fantassin sur un Faucheur), il porte jusqu'à 3,1 m d'un mur ; à 10 m/s, 1,5 m. enabled false = ancien comportement.
- **`enemies.json` `ai/_doc_area_cover`** : Couvert contre les zones d'effet (GDD Combat & dégâts, cas limite « Zone d'effet à travers un mur », 2026-12-03 ; src/gameplay/combat/area_cover.gd, appelé par Combat.apply côté serveur) : un paquet de zone (area) ne touche pas une cible si un élément fixe du décor (StaticBody3D du calque 1 sans combat_profile : mur, colonne, fût, socle, estrade) coupe le segment allant du centre du coup relevé de origin_lift_m au buste de la cible (pieds + target_lift_m ; boss : boss_target_lift_m). Vaut dans les deux sens : explosion du Pétard, onde de choc des boss, et zones des héros. Pas de couvert sous min_distance_m à l'horizontale, ni pour les zones douces (sol qui brûle), ni pour exempt_tags : zones de boss dont le télégraphe montre la forme exacte, et pièges au sol. Socle (0,9 m) : couvre quand on s'accroupit derrière, à hauteur du centre du coup. enabled false = ancien comportement.
- **`enemies.json` `ai/_doc_targeting`** : GDD IA ennemie F1 : score = distance − threat_bonus si le héros a frappé dans les threat_window s ; hystérésis switch_margin / switch_cooldown. Provocation de la garde de Brèche (GDD Multijoueur PVE S1, 2026-11-22) : pendant sa garde, à moins de guard_radius m, le bonus passe à guard_threat_bonus, même sans frapper.
- **`enemies.json` `elite/_doc_targeting`** : Ciblage des Élites (2026-11-22, GDD IA ennemie F1) : par-dessus ai.targeting, menace par les dégâts récents comme les boss (le plus gros auteur de dégâts gagne damage_threat_bonus m, demi-vie damage_half_life s). Les ennemis normaux gardent la règle d'origine.
- **`enemies.json` `elite/_doc_visual`** : Signalement d'un Élite (audit point 16, 2026-12-04, enemy_base.gd > _make_elite) : il garde la teinte de son type (bible artistique §4 : rouge = corps à corps, vert acide = tirs, orange = feu) ; il se reconnaît à sa taille (scale) et à un liseré neutre blanc-argent : rim = intensité du liseré (StandardMaterial3D.rim, 0 à 1), rim_tint = part de la couleur du corps dans le liseré (0 = blanc de la lumière, neutre). Pas d'or : réservé aux récompenses.
- **`enemies.json` `modeles_tripo/_doc`** : Modèles Tripo riggés du Faucheur, du Tank et du Pétard (2026-12-09, tools/blender/rig_ennemis_tripo.py, src/gameplay/enemies/enemy_shapes.gd > TRIPO_MODELS). actif = false : retour aux modèles procéduraux de build_enemies.py, sans rien changer d'autre.
- **`enemies.json` `materials/_doc`** : Matières des modèles 3D par type (audit 2026-12-04 point 44, src/core/toon.gd > material_settings) : metallic, roughness, specular remplacent le bridage par défaut du rendu peint (rugosité ≥ 0,75, métal ≤ 0,15) ; un type absent le garde. surfaces > <nom du matériau du GLB> : réglages propres à ce matériau. wear : usure procédurale sans image (bruit en rugosité × [roughness_min, 1] ; grime = assombrissement maximal en salissure, grime_scale = répétitions par mètre). warm_glow : les parties laiton / ambre de la texture (teinte hue_min à hue_max, 0-1) s'allument en color à energy — ambre discret, hors du rouge (corps à corps) et de l'orange vif (feu), bible artistique §4.
- **`enemies.json` `types/tank/_doc_telegraph`** : Audit du 2026-12-04, point 25 (tank.gd) : le coup touche jusqu'à slam_range + slam_hit_margin (m, × échelle) dans un cône de 2 × slam_half_angle ; un cône rouge de cette taille exacte est posé au sol dès le début de la préparation. Le Tank suit le héros pendant les turn_lock_fraction premiers pourcents de la préparation, puis son orientation se fige : le contournement devient possible.

## Open Questions

1. **Lisibilité sans jetons d'attaque** : à revoir au test de jeu ; si les morts semblent injustes à 20+ ennemis,
   réintroduire une limite (ex. 3 corps-à-corps en préparation par héros).
2. Indicateur de cible en coop (savoir qui un Élite vise) : utile ou trop chargé ?
3. Le Pétard repoussé crédite-t-il les kills au héros en PVP (troll de l'équipe adverse) ? À trancher avec Objectifs PVP (23).
4. Noms définitifs du Tank et du Pétard (ton sarcastique du jeu).
