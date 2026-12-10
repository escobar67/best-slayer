---
status: reverse-documented
source: src/gameplay/player/player.gd, src/gameplay/player/boomerang.gd
date: 2026-11-08
verified-by: Juan David
---

# Héros & compétences

> **Reverse-documented from implementation**, puis étendu : généré par `/design-system` (rétro-documentation) à partir de
> `player.gd` (combo, compétence) et `boomerang.gd`, le 2026-11-08, complété par les décisions de l'auteur du même jour
> (kit à 4 pièces avec ultime sur E, attaque propre à chaque héros, stats très différentes selon le rôle, passif créatif).
> Quand ce document et le code ne sont pas d'accord, ne pas supposer que le document est l'exigence.

> **Status**: Approved
> **Author**: Juan David + Claude (mode lean)
> **Last Updated**: 2026-11-08
> **Last Verified**: 2026-11-08
> **Implements Pillar**: Pilier 1 — Facile à prendre en main, difficile à maîtriser ; Pilier 3 — Les objets changent la
> façon de jouer (les objets modifient le kit)

## Summary

Un héros = un **profil de stats très marqué** selon son rôle + un **kit de 4 pièces** : attaque (clic gauche, propre au
héros), compétence (clic droit, recharge), **ultime** (E, jauge qui se remplit en combattant) et **passif** (toujours
actif, qui lie les autres pièces). Le dash et le saut sont communs. Le MVP livre un héros, le **Fantassin Consumé** (ex-« Fantassin
Rouillé », identité changée le 2026-11-25) : combo d'épée, Lame boomerang, passif **Emprise** (ex-« Rouille mordante » :
le combo marque, la lame arrache les marques) et ultime **Tempête dévorante** (ex-« Tempête de ferraille »). Les héros se débloquent sans mur de progression et n'ont aucune puissance persistante.

## Overview

Ce système définit le cadre commun des héros (rôles, bandes de stats, règle d'équilibre, structure du kit, jauge d'ultime,
données) et le contenu du héros 1. Les mouvements viennent du Contrôleur (3), les dégâts passent par Combat (5), les
stats par Stats & modificateurs (4). Les objets peuvent modifier chaque pièce du kit (ex. Boomerang Jumeau). Données :
`assets/data/heroes/<id>.json`.

## Player Fantasy

« Ce héros a une façon de jouer, et je la maîtrise. » Chaque héros se sent différent dès la première seconde : le Rempart
encaisse et avance lentement, l'Assassin traverse tout mais meurt en trois coups. Avec le Fantassin, on enchaîne trois coups
d'épée, on lance la lame à travers la ligne marquée, on la rattrape au vol… et quand la jauge est pleine, huit lames
balaient l'écran.

## Detailed Design

### Core Rules

1. **Kit en 4 pièces** : *Attaque* (clic gauche), *Compétence* (clic droit), *Ultime* (E, remappable — nouvelle action
   `ultimate` à ajouter au Contrôleur), *Passif*. Plus le dash et le saut communs. Le joueur n'apprend que **6 actions**.
2. **Attaque propre à chaque héros** : même touche, mais forme, portée, rythme et sensation propres (épée en arc, tirs,
   griffes…). Elle utilise les phases de Combat (préparation → active → récupération).
3. **Compétence à recharge** : recharge de base propre au héros, modifiée par `skill_cooldown` (plancher de Stats). La
   compétence ne se lance pas pendant un étourdissement ni la mort.
4. **Ultime à jauge** (F2) : jauge de 0 à 100 qui se remplit en combattant. Pleine → E lance l'ultime et la vide. La jauge
   est **conservée à la mort** et remise à 0 en fin de partie. Elle ne se vide jamais seule.
5. **Passif** : toujours actif, sans touche. Il doit **lier au moins deux pièces du kit** (règle de design : un passif qui
   ne fait qu'ajouter une stat est refusé).
6. **Rôles et stats très marquées** : chaque héros a un rôle (Rempart, Combattant, Assassin, Tireur, Arcaniste, Soutien)
   et des stats de base dans les bandes du rôle (tableau ci-dessous). Les écarts sont volontairement grands.
7. **Règle d'équilibre : profil de dégâts par rôle** (décision de Juan David, 2026-12-02 : « il est normal que tous
   les persos ne font pas les mêmes dégâts. Sur une partie coop on va forcément avoir ceux qui font des plus gros dégâts
   aux boss et ceux qui sont là pour éliminer vite les vagues. D'autres la défense etc. Il y a un vrai juste milieu à
   avoir »). Chaque rôle a une bande de dégâts **sur boss** et **en vague**, relative au Fantassin, mesurée en jeu
   (tableau « Profil de dégâts par rôle ») ; **plancher solo** : aucun héros ne met plus de 1,5 fois la durée maximale
   visée pour tuer un boss (GDD Boss scriptés F1). Le **score de puissance** F1 (fenêtre [0,95 ; 1,05]) est
   **indicatif** depuis cette décision : calculé et affiché, il ne bloque plus, en attendant des parties à la main.
8. **Les objets modifient le kit** : un objet peut changer une pièce (nombre de projectiles, forme, effet). Les modifications
   sont déclarées dans les données de l'objet et visées par une **étiquette** de pièce (`attack`, `skill`, `ultimate`,
   `passive`) et, si besoin, par l'identifiant d'un héros.
9. **Pas de puissance persistante** : un héros débloqué arrive toujours au niveau 1 avec ses stats de base.
10. **Déblocage** : le héros 1 est disponible d'emblée ; les suivants se débloquent par Méta-progression (18) sans mur
    (ex. finir une partie, quel que soit le résultat). En PVP, chaque héros n'est pris qu'**une fois par équipe**.
11. **Données** : `assets/data/heroes/<id>.json` contient stats de base, paramètres du kit et coûts de jauge. Aucune
    valeur d'équilibrage dans les scripts.
12. **Autorité serveur** : le serveur valide les lancers (recharge, jauge) ; le client prédit l'animation et le son.

### Bandes de stats par rôle

| Rôle | PV | Vitesse (m/s) | Armure | Recharge du dash | Particularité |
|---|---|---|---|---|---|
| **Rempart** | 160 – 200 | 5,5 – 6,0 | 30 – 40 | 1,0 s | Recul subi réduit (`kr` 0,4) |
| **Combattant** | 100 – 130 | 6,8 – 7,2 | 10 – 20 | 0,7 s | Polyvalent |
| **Assassin** | 70 – 80 | 8,0 – 8,5 | 0 | 0,5 s | Critique de base 15 % |
| **Tireur** | 80 – 90 | 6,8 – 7,0 | 0 – 5 | 0,7 s | Attaque à 12 – 18 m |
| **Arcaniste** | 75 – 85 | 6,3 – 6,6 | 0 | 0,8 s | Dégâts de compétence élevés |
| **Soutien** | 95 – 110 | 6,8 – 7,0 | 5 – 15 | 0,7 s | Effets sur les alliés (coop) |

### Profil de dégâts par rôle (décision de Juan David, 2026-12-02)

Rapports au Fantassin des dégâts par seconde **mesurés en jeu** au banc d'essai (`tools/balance/banc_mannequins.gd` :
niveau 1, sans objet, bot sans ultime ; « boss » = une cible au gabarit du Contremaître, « vague » = moyenne d'un groupe
serré et d'une vague étalée de 8 mannequins). Données : `heroes/roles.json > damage_profile`, mesures dans
`heroes/<id>.json > balance > measured` (à relancer après tout changement de kit). Test :
`tests/unit/heroes/heroes_balance_test.gd`.

| Rôle (héros) | Boss | Vague | Mesuré le 2026-12-02 après réglage (boss / vague) |
|---|---|---|---|
| Combattant (Fantassin, référence) | 1 | 1 | 1 / 1 |
| Rempart (Brèche) | 0,65 – 0,8 | 0,9 – 1,0 | 0,77 / 0,92 |
| Assassin (Demain-9) | 1,2 – 1,35 | 0,8 – 0,9 | 1,29 / 0,82 |
| Arcaniste (Sévère) | 0,8 – 0,9 | 1,2 – 1,35 | 0,84 / **0,80** au banc (écart connu) ; en partie réelle, vagues finies ≈ 1,3 fois plus vite que le Fantassin |

Écart connu : au banc, Sévère reste à 0,80 en vague, mais le banc la sous-estime (de vrais ennemis convergent dans son
Sceau) : en parties mesurées, ses vagues finissent en 23 à 49 s contre 46 à 65 s pour le Fantassin, et ses parties
durent 17 à 21 min (cible 25 à 30). Une 1re passe plus forte (Sceau 42, rayon 3,8 m) les finissait deux fois plus vite :
elle a été ramenée aux valeurs ci-dessous le même jour. Réglage appliqué
le 2026-12-02 (avant → après) : Brèche combo 15/18/34 → 16/19/40, Remparts 26 → 42, onde de rupture 2,8 → 3,9 m ;
Demain-9 combo 10/12/26 → 22/25/62, portée 2,15 → 2,4 m, Aller-retour 23 → 34, marque 12 → 22, recharge 3,6 → 3,0 s ;
Sévère croissants 12/15/34 → 11/14/32, séparation 2,6 → 3,4 m, Sceau 3 → 4 pulsations de 12 → 32, détonation 26 → 70,
rayon 2,5 → 3,2 m, recharge 5,5 → 3,6 s, flammèches 7 → 18. Rapport : `production/qa/equilibrage-roles-2026-12-02.md`.
Audit des héros 2026-12-05 (`audits/heros-2026-12-05/severe.md` §2.8) : une pulsation de 32 tuait Faucheur, Tireur et Pétard, la
détonation ne servait à rien en vague. Sceau : pulsation 32 → 20, rayon 3,2 → 3,6 m, détonation = 40 + 25 × pulsations déjà
tombées (65 / 90 / 115) ; maximum 175 (166 avant), Sceau laissé seul 80 (128 avant).
Audit des héros 2026-12-05 (`demain_9.md` §7) : Demain-9 combo 22/25/62 → 21/23/55, Aller-retour 34 → 38, marque 22 → 34, recharge
3,0 → 2,6 s, plancher de recharge 1,0 → 1,4 s. Banc (cloud) : cible 120 → 116 DPS, part de la compétence 15 → 21 %.
Audit des héros 2026-12-05 (`fantassin.md` §2.1, §2.4, §2.5) : Fantassin combo 10/10/34 → 12/12/30 (même total ; le coup 1 tue le
Pétard), Estoc plongeant 34 → 26 et récupération 14 → 18, Lame montante seulement dans la fenêtre d'enchaînement
(elle effaçait la récupération du coup : saut + estoc + finisher à 59-74 DPS contre 47,6). Banc du Fantassin inchangé.
Passif de Sévère « Braise royale » (audit des héros 2026-12-05, il était vide) : chaque croissant, tesson ou projectile
d'Éventail qui touche pose 1 braise (3 au plus, 4 s). La détonation du Sceau consomme les braises des ennemis touchés :
+10 par braise (× dégâts de compétence). Sur un boss, +30 par détonation, environ +8 DPS. Lie l'attaque et la compétence (règle 5).

### Héros 1 — Le Fantassin Consumé (Combattant, référence)

**Identité (décision de Juan David, 2026-11-25)** : la rouille est abandonnée, « hors sujet ». Comme sur sa planche,
le Fantassin est **consumé par une énergie turquoise** qui fissure sa peau, son épée et ses lames (référence : Viego,
*League of Legends*) ; il dévore l'énergie de ce qu'il frappe. Noms : **Le Fantassin Consumé**, passif **Emprise**,
ultime **Tempête dévorante** ; augments « Emprise profonde », « Tranche dévorante », « Tempête d'Emprise ». Les noms
internes (`rust_marks`, `storm_rust`, `rust_burst`…) restent tels quels pour ne casser ni les données ni le réseau.

**Stats de base** : 100 PV, 7,0 m/s, 10 armure, dash 0,7 s, `kr` 0.

**Attaque — Combo d'épée** (existe) : 3 coups en arc de 140°, portée 2,8 m, 0,24 s chacun, fenêtre d'enchaînement 0,4 s.
Dégâts 12 / 12 / 30 (finisher ×1,4 de taille, plus large), recul 4 / 4 / 14 (`fantassin.json`, audit des héros 2026-12-05). Le finisher interrompt les préparations
(Combat F7). Le héros avance à 35 % de sa vitesse pendant un coup.

**Compétence — Lame boomerang** (existe) : recharge 3,5 s. La lame part tout droit (22 m/s, 13 m au plus, revient plus tôt
si elle touche un mur), puis revient vers le héros (26 m/s). Elle touche **à l'aller et au retour** (une fois par ennemi
et par trajet), 12 dégâts, recul 3. Re-clic droit pendant le vol : **rappel immédiat**. La **rattraper** rend 50 % de la
recharge restante. Elle renvoie les orbes ennemis qu'elle croise (nouveau).

**Passif — Emprise** (ex-« Rouille mordante », inspiré de l'« arrachement » de Kalista et des marques de Vayne dans *League of
Legends*, et des synergies attaque/lancer de *Hades*) :
- chaque coup du combo pose **1 marque d'Emprise** sur l'ennemi (max 3, durée 4 s, rafraîchie à chaque coup) ;
- quand la Lame boomerang touche un ennemi marqué, elle **arrache** toutes ses marques : +12 dégâts par marque (8 avant
  le 2026-11-22, relevé pour la parité à 20 min du GDD Multijoueur PVE B10), et
  −0,3 s de recharge de la lame par marque arrachée ;
- arracher **3 marques d'un coup** fait éclater la ferraille : zone de 2,5 m, 16 dégâts autour de l'ennemi (2 m et 10
  avant l'audit des héros du 2026-12-05) ;
- **Consumé** : chaque marque arrachée rend **1 PV** (`passive.heal_per_mark`, audit 2026-12-05 : il dévore l'énergie
  pour survivre, environ 2 PV/s au contact).
Boucle de maîtrise : marquer plusieurs ennemis au combo, puis les aligner pour qu'un seul lancer (aller **et** retour)
les arrache tous.

**Ultime — Tempête dévorante** (ex-« Tempête de ferraille ») : le héros bondit légèrement (0,3 s de préparation visible, invulnérable
0,5 s), puis projette **8 lames en étoile** (360°) qui partent à 9 m et reviennent vers lui. Chaque lame touche à l'aller
et au retour : 30 dégâts par passage (18 avant l'audit des héros du 2026-12-05), recul 5, et **arrache les marques** comme la Lame boomerang (sans réduire sa
recharge). Coût : jauge pleine (100).

### States and Transitions (par pièce du kit)

| Pièce | États |
|---|---|
| Compétence | *Prête* → (clic droit) *En vol* → (rattrapée / perdue) *Recharge* → *Prête* |
| Ultime | *En charge* (0 – 99) → *Prête* (100) → (E) *Lancement* (0,3 s) → *Active* → *En charge* (0) |
| Passif | Marques par ennemi : 0 → 1 → 2 → 3 ; expiration après 4 s sans coup ; arrachées → 0 |

### Interactions with Other Systems

| Système | Ce qui passe | Sens |
|---|---|---|
| Contrôleur du héros (3) | Action `ultimate` (E) ; direction de lancer imposée ; avance réduite pendant les coups | ↔ |
| Combat & dégâts (5) | Phases d'attaque, zones actives, dégâts typés, recul, interruption, renvoi ; événements pour la jauge | ↔ |
| Stats & modificateurs (4) | Stats de base du héros ; `damage`, `attack_speed`, `skill_cooldown`, `skill_damage` | Stats → Héros |
| Objets & raretés (8) | Modifications du kit par étiquette (`attack`, `skill`, `ultimate`, `passive`) | Objets → Héros |
| Gestion de partie (6) | Jauge conservée à la mort ; état détruit en fin de partie | Partie → Héros |
| Méta-progression (18) | Héros débloqués | Méta → Héros |
| HUD (25) | Recharge de la compétence, jauge d'ultime, marques sur les ennemis | Héros → HUD |
| Profil (21) | Stats par héros (parties, victoires) | Héros → Profil |

## Formulas

**F1 — Score de puissance** (règle d'équilibre entre héros, multiplicatif pour que les écarts se compensent) :
`P = (EHP / EHP_ref)^0,4 × (DPS / DPS_ref)^0,4 × (vitesse / 7,0)^0,2 × (1 + C)`, avec
`EHP = PV / (1 − min(A / (A + 100), 0,6))` (Combat F1, armure), `DPS` = dégâts moyens par seconde d'une rotation de
référence de 10 s sur une cible (attaque + compétence, sans ultime ni objets) et `C` = **bonus de contrôle** (étourdissements,
reculs forts, soins ; 0 pour le Fantassin). Exigence : `P ∈ [0,95 ; 1,05]` — **indicative depuis le 2026-12-02**
(voir R7 et « Profil de dégâts par rôle »).
*Référence* : Fantassin → `EHP_ref = 100 / (1 − 10/110) = 110`, `P = 1,00`.
*Exemples* : Rempart à 180 PV, 35 armure, 5,8 m/s → EHP ≈ 277 (×2,52) ; pour P ≤ 1,05 avec `C = 0`, son DPS doit être
≤ ~0,49 × DPS_ref. Assassin à 75 PV, 0 armure, 8,3 m/s → pour P ≥ 0,95, DPS ≥ ~1,18 × DPS_ref.

**F2 — Jauge d'ultime** (Fantassin) : `+0,5` par coup qui touche (combo ou lame, par ennemi), `+1` par ennemi tué *(valeurs réduites le 2026-11-08 après simulation : +1/+3 donnaient un ultime toutes les ~25 s)*,
`+5` par éclat d'Emprise (3 marques), `+10` par interruption, `+1` par tranche de 5 dégâts subis. Plafond 100.
Cible : un ultime toutes les **60 – 90 s** en milieu de partie (≈ 40 coups + 15 kills par minute → ~85 points/min).
Les coups de l'ultime lui-même ne remplissent pas la jauge.

**F3 — Emprise** : dégâts d'arrachement `12 × m` (m = marques, 1 – 3 ; `passive.rip_damage_per_mark`, 8 avant le
2026-11-22), multipliés par `skill_damage` et `damage`
comme la lame ; réduction de recharge `0,3 × m` s (pas de recharge négative). Éclat (m = 3) : 16 dégâts dans 2,5 m,
hors ennemi d'origine. Soin `1 × m` PV (`heal_per_mark`), jamais au-delà des PV max ni à terre.
*Exemple* : lame (12) sur un ennemi à 3 marques → 12 + 36 = 48 dégâts, −0,9 s de recharge, éclat de 16 autour, +3 PV.

**F4 — Recharge de la lame** : `recharge = 3,5 × skill_cooldown` (plancher de Stats) ; rattrapage :
`restant × (1 − 0,5)` ; arrachement : `restant − 0,3 × m`.

## Edge Cases

- **Lame rappelée avant d'avoir touché** : elle peut encore toucher au retour (comportement actuel, voulu).
- **Héros qui meurt avec la lame en vol** : la lame disparaît ; pas de remboursement ; la recharge continue pendant la mort.
- **Ultime lancé pendant un étourdissement** : impossible (comme la compétence).
- **Marques sur un ennemi qui meurt** : perdues ; les éclats ne s'enchaînent pas sur des ennemis morts.
- **Boomerang Jumeau + passif** : chaque lame arrache séparément ; une lame qui passe sur un ennemi déjà arraché ne fait
  que ses dégâts de base.
- **Plusieurs Fantassins en coop** : les marques sont **par héros** (chacun arrache seulement les siennes).
- **PVP** : la jauge d'ultime se remplit aussi sur les héros adverses ; marques visibles par l'adversaire.

## Roster jouable en prototype

Le menu principal propose quatre héros. La sélection s’applique à l’arène, au hub et à la Cour des Astres Morts.
La garde-robe affiche les caractéristiques et le guide près du mannequin permet de pratiquer chaque kit.

| Héros | Attaque | Compétence et passif | Ultime |
|---|---|---|---|
| Brèche | Droite, gauche, rupture. Projette chaque rempart à mi-distance, puis les fait converger pour déclencher une onde | Referme les arches. Les dégâts subis en garde alimentent le lancer, déclenché par une seconde pression (audit des héros 2026-12-05 : stock = coup reçu avant garde et armure × 0,6, plafond 40 ; la garde qui expire avec un stock relance les remparts ; en garde, pas de combo et vitesse ×0,7) | Citadelle de Faille. Un séisme violet s’étend depuis Brèche et repousse les ennemis sur son passage (90 dégâts, plus le stock de garde ; audit des héros 2026-12-05) |
| Sévère | Lance la première moitié de ses croissants, puis la seconde, en arc et en file. Les croissants restent en place brièvement. Le troisième clic les écarte et inflige davantage de dégâts | Pose un Sceau de braise à quatre pulsations. Une séparation qui touche dans le sceau déclenche sa détonation | Couronne ardente (95 dégâts, préparation 0,7 s depuis l'audit des héros 2026-12-05). Les fragments tournent devant Sévère avant de projeter un cône qui blesse et repousse |
| Demain-9 | Trois coups de pied rapides. Le dernier marque la cible | Bondit et pose un appui. Une seconde pression la ramène et frappe sur le retour, avec un bonus sur les cibles marquées | Trois secondes d’avance : 4 appuis de 26 répartis à tour de rôle sur les 4 cibles les plus proches (tous sur une cible seule), puis un écho par appui ; préparation 0,6 s, invulnérable jusqu’au retour (audit des héros 2026-12-05 : 36 → 208 dégâts en duel) aux mêmes positions |

Le dash de Brèche est court et invulnérable. Le Bélier percute les ennemis sur sa trajectoire. Une attaque pendant le dash déclenche une onde à l’arrivée, suivie d’une brève récupération. Une attaque en l’air fend le sol à l’atterrissage, repousse les ennemis et ouvre directement la Rupture si elle touche. Avec l'onde, la recharge du dash court depuis la fin de sa récupération (audit des héros 2026-12-05 : la boucle Bélier + onde toutes les secondes faisait environ 80 DPS invulnérable).

Demain-9 enchaîne un coup de pied frontal, un crochet et un talon retourné. Elle conserve son élan pendant le combo. Son coup de pied en dash et son Piqué ont une récupération plus longue s’ils ratent. Temps volé rend 12 % des dégâts directs et 4,5 % des dégâts de zone au contact. La réserve de soin de 8 PV se recharge à raison de 6 PV par seconde.

Sévère lévite : elle n'a ni cycle de marche ni saut. Elle flotte à 0,22 m du sol, la robe traînant derrière elle quand elle
se déplace. La touche de saut déclenche une **élévation** : même hauteur qu'un saut (environ 1,5 m), montée plus lente
(5,4 m/s, gravité ×1 au lieu de ×2,2) et chute plafonnée à 3,4 m/s. Son attaque en l'air ne plonge pas : elle reste
suspendue 26 ticks, ses croissants piquent vers le sol et déclenchent au 13ᵉ tick une onde de choc de feu devant elle (`forward_offset` 3,2 m)
(28 dégâts, rayon 3,4 m, recul 14) qui fait aussi détoner le Sceau de braise ; puis elle redescend doucement et se pose
sans impact. Une seule attaque aérienne par envol. Valeurs dans `assets/data/heroes/severe.json` > `levitation`.
Sons propres (refaits le 2026-11-25, demande de Juan David : « ça ne fait pas assez feu ») : tous ses sons — combo, impact, séparation, Éventail, Frappe céleste, Sceau, Couronne, envol, pose, glissement, outils, coup chargé prêt — sont montés par `tools/audio/build_severe_sfx.py` à partir d'enregistrements réels de feu, sans aucune synthèse : ses croissants partent comme des boules de feu, éclatent en flammes, ses gros sorts sont des déflagrations et des brasiers qui ronflent, avec un fond grave et sombre dessous ; le velours de sa robe s'entend quand elle s'élève, glisse ou se pose.
Son modèle 3D (`chr_severe_rig.glb`) et ses 15 animations sont produits par `tools/blender/build_severe.py`.
**Posture de monarque (2026-11-15, demande du créateur : « pas naturelle à se tenir en A », inspiration : un
souverain qui commande d'une main).** Au repos, menton haut et buste droit, la main droite tendue devant elle à
hauteur de taille, avant-bras à l'horizontale et paume vers le ciel, comme si elle tenait une braise (corrigé le même
jour : « il y a un pb avec les bras », l'avant-bras remontait vers l'épaule et le poignet paraissait cassé), la gauche
basse le long de la robe ; en déplacement elle glisse buste droit, la main levée devant elle et l'autre qui
traîne avec la robe ; en lévitation, même asymétrie, bras un peu plus ouverts. Les poses sont dans
`tools/blender/severe_motion.py`, qui réécrit seulement les animations du GLB (`--apply`) sans toucher au maillage, à
la tête ni à la texture. Présentation seulement.

**Armes (2026-11-12).** Les trois armes viennent d'un GLB fourni par le créateur, séparé et retouché par
`tools/blender/build_weapons.py` : épée d'énergie bleue du Fantassin (`wpn_epee_fantassin.glb`, tenue en main droite),
remparts d'ivoire à gemmes violettes de Brèche (`wpn_remparts_breche.glb`), croissant de braise de Sévère
(`wpn_croissant_severe.glb`, un exemplaire par croissant de son kit : 2 de base, sans limite haute). Chaque arme porte une aura
(`src/vfx/weapon_aura.gd`) : bleue le long de la lame, violette sur les remparts, lueur de braise sur les éclats de Sévère ; l'aura
flambe à chaque coup. La trace des coups du Fantassin est bleue, avec un voile dressé sur le bord d'attaque pour rester
lisible depuis la caméra de jeu ; les croissants en vol laissent une traînée de flammes. Aucune valeur de jeu ne change.

**Fidélité des modèles aux planches (2026-11-13).** Les textures des quatre héros sont repeintes à partir de leurs
planches de référence (`design/art/concepts/chr_*`, `design/art/trellis/*_tpose_face.png`) par
`tools/blender/reproject_reference.py <héros> <dossier> --apply` : maillage, UV, squelette et animations ne changent pas.
Le Fantassin porte en plus une texture de détails lumineux (fissures cyan du visage, des bras et de la cape) et sa croix de
lames du dos est reconstruite d'après la planche (`build_fantassin_lames.py`) ; Sévère retrouve les épines noires de son
épaule droite (`build_severe_epines.py`, accrochées à l'os du buste). Après un nouveau `build_severe.py`, relancer ces deux
scripts pour Sévère. Les réglages de rendu d'un héros (contour, luminosité, éclat des détails lumineux) sont dans le bloc
`look` de `assets/data/heroes/<héros>.json` ; sans bloc, les valeurs par défaut du code s'appliquent. Aucune valeur de jeu
ne change. Captures avant / après : `production/qa/evidence/modeles-*.png` (`tools/qa/capture_modeles.gd`,
`capture_modeles_jeu.gd`).

**Revue des augments (2026-11-13).** Demande de Juan David : revoir chaque augment, retirer ou refaire les faibles,
en créer qui servent le kit et le style de chaque héros. Revue et équilibrage : `design/audits/augments-2026-11-13/`
(`revue.md`, `equilibrage.md`). Statut : **implémenté**, à valider au ressenti.

- **Retirées** (rayon ou portée seuls, sans décision de jeu, ou sans effet mesurable) : Lame voyageuse, Rappel fulgurant,
  Arches télescopiques, Braises rampantes, Faille profonde SR, Paradoxe amplifié SR, Double couronne SR, Cœur de
  fournaise L, Acier vivant R. Les stats restent dans `stats.json` (forge, anciennes sauvegardes).
- **Refaites** : Lame en résonance → Tranche dévorante ; Tank résonant → Parade parfaite ; Faille profonde L → Citadelle
  chargée ; Soufflet ardent (intervalle → pulsations en plus) ; Seconde suspendue → Premier pas ; Nouvel appui → Boucle
  temporelle (rend l'Aller-retour, plus le dash de 0,5 s) ; Rythme vital → Temps rendu ; Paradoxe amplifié L → Trois temps.

| Héros | Pièce | Augment (stat ou effet) | Effet |
|---|---|---|---|
| Fantassin | Compétence | Tranche dévorante (`recall_rust_marks` R 2, É 2 + `recall_cut_mult` +1) | Le coup armé par le rappel pose des marques d'Emprise en plus ; l'épique double son bonus (+6 → +12) |
| Fantassin | Ultime | Tempête d'Emprise (L, effet `storm_rust`) | Lames d'ultime +50 % ; elles arrachent l'Emprise puis la reposent (3 marques) ; lame rechargée ; les éclats ne remplissent pas la jauge pendant 5 s (`burst_gain_lock`) |
| Fantassin | Ultime | Ressac d'acier (L, effet `storm_undertow`) | 4 lames naissent au bord (6 m) et convergent vers le héros à pleine puissance (`damage_ratio` 1,0, bonus de la Tempête d'Emprise compris), elles arrachent l'Emprise ; le ressac aspire les ennemis du cercle (`pull_force` 14, boss exclus) |
| Fantassin | Passif (règle) | Plafond par lancer (`passive.cooldown_cut_max_per_throw` 2,4 s) | Un arrachement ne rend plus de recharge au-delà de 2,4 s par lancer |
| Brèche | Compétence | Parade parfaite (`perfect_guard_time` R 0,17 s, É 0,27 s + stock ×1,3) | Élargit la **parade de base** (audit des héros 2026-12-05, `skill.parry_window_s` 0,15 s) : un vrai coup (pas un tick de zone) encaissé juste après la pose de la garde remplit le stock et étourdit l'attaquant `skill.parry_stun_s` (0,5 s). La plus grande des deux fenêtres compte |
| Brèche | Ultime | Citadelle chargée (L, `citadel_stock_mult` 3) | Le stock de garde ×3 s'ajoute à la vague, puis 3 s de garde (`ultimate.charged_guard_time`) ; le stock repris repart seul à la fin (`auto_throw`) |
| Brèche | Ultime | Citadelle inversée (L, effet `citadel_gravity`) | Attire depuis 1,5 × le rayon (`pull_radius_mult`), puis la vague frappe 0,4 s plus tard sans recul (`release_knockback` 0) et étourdit 0,6 s (`stun`) ; boss non attirés ni étourdis |
| Sévère | Compétence | Soufflet ardent (`braise_pulses_add` R +1, É +2, borne 3) | Pulsations du sceau en plus, flammèches comprises |
| Sévère | Compétence | Braise contenue (`seal_contained_mult` R 1, É 1,5 ; 2 avant l'audit des héros du 2026-12-05) (unité de budget 0,5 → 0,4) | Détoner le sceau ajoute ses pulsations **de base** restantes × facteur (celles du Soufflet ardent ne comptent pas) et lance les flammèches de toutes ses pulsations restantes : détoner tôt ne fait plus perdre de dégâts |
| Sévère | Attaque | Chute ardente (`air_detonate` R) | L'onde de l'attaque aérienne fait détoner le sceau à toute distance et rend 1 s de recharge (`levitation.air_cast.seal_refund`) |
| Demain-9 | Compétence | Premier pas (`outbound_mark` R 1, É 2) | L'aller marque les ennemis traversés ; épique : + 50 % des dégâts du retour (`skill.outbound_damage_ratio`) |
| Demain-9 | Compétence | Boucle temporelle (`return_skill_refund` SR 0,35, L 0,5 ; audit 2026-12-05 : 0,7 cassait Premier pas + Boucle) | Un retour marqué rend cette part de la recharge de l'Aller-retour, jamais sous le plancher `cooldown_cut_floor` (1,4 s) |
| Demain-9 | Passif | Temps rendu (`return_reserve` R 1, É 2) | Un retour marqué remplit la réserve de Temps volé (épique : réserve ×1,5), au plus toutes les 3,6 s (`passive.return_reserve_icd`) |
| Demain-9 | Ultime | Trois temps (L, effet `echo_marks`) | Échos ×2 (`damage_bonus` 1,0), ils marquent leurs cibles 6 s (`mark_time`) ; le dernier recharge l'Aller-retour |
| Demain-9 | Ultime | Point zéro (L, effet `zero_point`) | Le dernier écho se referme en explosion (3,6 m) qui rejoue `pool_ratio` 0,5 des dégâts nominaux de l'ultime (appuis + échos) : 104 en duel |

Correctif : le Sablier Fêlé respecte le plancher de recharge du héros (Demain-9 : 1 s).

**Augments par kit (2026-11-12).** Chaque héros a au moins un augment par pièce de son kit (règle 8), sauf le passif
de Sévère, qui n'existe pas encore. Audit et relectures : `design/audits/heros-2026-11-12/`. Les valeurs sont dans
`assets/data/loot_items.json` (cartes), `stats.json` (bornes) et la fiche du héros (effets).

| Héros | Pièce | Augment (stat) | Effet |
|---|---|---|---|
| Sévère | Compétence | Flammèches (`ember_count_add`, rare +1, épique +2, au plus 4 au total : `stats.json`, 2026-11-22) | Chaque pulsation du Sceau de braise projette des flammèches à tête chercheuse, d'abord vers les ennemis hors du sceau (`skill.ember_*` : 9 dégâts de compétence depuis l'audit des héros du 2026-12-05, pile du Sceau (18 au passage des rôles du 2026-12-02, 7 le 2026-11-22), portée 10 m, sans recul) |
| Sévère | Attaque | Gerbe de tessons (`shard_count_add`, rare +2, épique +5, sans limite) | La séparation des croissants projette des tessons en éventail depuis le point de séparation (`attack.shard_*` : 8 dégâts d'attaque, 7 m, 12° entre deux tessons, 50° au plus) |
| Sévère | Ultime | Double couronne (`couronne_echo_mult`, légendaire 1,0, borne 1) | Seconde vague 0,5 s après la Couronne, à cette part des dégâts, portée ×1,4 ; chaque touche de cette vague pose `ultimate.echo_braises` × la part braises (3 au légendaire, 1 avec la Fournaise royale seule) |
| Sévère | Ultime | Couronne des bûchers (L, effet `crown_pyres`) | Jusqu'à 3 bûchers aux points d'impact, 0,55 s puis 0,75 × la Couronne en zone de 2,2 m ; chaque bûcher touche pour son compte (avant : une touche au total) |
| Brèche | Passif | Acier vivant (`armor_power_mult`, rare +0,3, épique +0,7, borne 2) | Multiplie le taux et le plafond d'Acier résonant |
| Brèche | Compétence | Blindage réactif (`guard_armor_add`, rare 1, épique 2, borne 3) | Chaque coup encaissé en garde donne +2 d'armure × niveau pour toute la partie, plafond 20 × niveau ; conservé à la mort et à la reprise |
| Fantassin | Attaque | Rallonge d'énergie (`sword_reach_mult`, rare +15 %, épique +35 %, borne +90 % avec la forge) | Une lame d'énergie prolonge l'épée ; portée du combo, du renvoi d'orbes et de l'arc affiché |
| Fantassin | Passif | Emprise profonde (`rust_marks_add`, super rare +1, 2 exemplaires) | Une marque d'Emprise de plus par ennemi ; l'éclat part toujours à 3 marques |
| Demain-9 | Attaque | Mesure d'avance (`kick_cooldown_cut`, rare 0,2 s, épique 0,45 s) | Chaque coup de Contretemps qui touche raccourcit la recharge de l'Aller-retour, une fois par coup, jamais sous `skill.cooldown_cut_floor` (1 s) |

Décisions prises avec ce lot (à valider au ressenti) :
- **Acier résonant étalé** : `passive.armor_damage_per_point` passe de 0,005 à 0,0034, plafond inchangé (+40 %). Le
  plafond est atteint à +118 d'armure, soit la borne de la stat : chaque point d'armure compte jusqu'au bout. Une carte
  d'armure donne moins qu'avant (Plaques épique : +20 % au lieu de +30 %). Le gain s'affiche sur la fiche Tab et sur
  les cartes d'armure (« Dégâts gagnés grâce à l'armure »).
- **Les tessons et les flammèches ne remplissent pas la jauge d'ultime** (`ultimate.tags`) : sinon un ultime toutes
  les 21 s avec 8 tessons.
- **Brèche reste au-dessus de la bande de puissance** (≈ 1,36 sans objet, ≈ 1,49 à cartes égales). La contrepartie
  (baisser ses dégâts de base) est chiffrée dans `augments-equilibrage.md` §5 et attend l'arbitrage du créateur.

**Sévère : croissants sans limite, en orbite (décision du créateur, 2026-11-12).** Aucune limite de projectiles :
croissants, flammèches et tessons s'empilent sans plafond (cartes, forge). Au repos, les croissants tournent autour
d'elle en chaîne, les uns derrière les autres, sur des motifs qui s'enchaînent toutes les 3,4 s : au-dessus des
épaules, autour de la taille, en vague (inspiration : les lames d'Irelia). **Un clic gauche lance un croissant**
(révisé le 2026-11-12, demande du créateur ; avant : deux volées de la moitié chacune), dans l'ordre de la chaîne, à
gauche puis à droite en alternance, chaque paire un peu plus écartée ; quand tous sont partis, le clic suivant les
écarte (finisher, +8 dégâts par croissant au-delà de deux). Ceux déjà lancés restent en place tant qu'on continue de
cliquer. Les traînées s'espacent quand ils sont nombreux, pour garder un
coût d'affichage borné. Valeurs : `severe.json` > `orbit`, `attack.volley_stagger`, `attack.finisher_bonus_per_extra`.

**Sévère : éclats d'obsidienne (décision du créateur, 2026-11-12).** Les croissants ne sont plus de grosses cornes
enflammées : chaque projectile est un **éclat d'obsidienne fin, arraché**, à facettes (verre noir), avec une lueur de
braise collée à la pierre, une fissure de magma sur l'arête et un reflet qui file vers la pointe. Plus aucune fumée ni
flamme autour : en vol comme au repos, la traîne est un filet de lumière fin. Maillage procédural
(`src/vfx/obsidian_shard.gd`), forme dans `severe.json` > `crescent_shape` ; le modèle `wpn_croissant_severe.glb`
n'est plus affiché. Présentation seulement.

**Fantassin : lames supplémentaires (décision du créateur, 2026-11-12).** Carte épique « Lame de renfort »
(`blade_count_add` +1, sans limite, cumulable avec le Boomerang Jumeau) : chaque exemplaire ajoute une lame au lancer,
en éventail centré ; l'écart entre lames (22°) se resserre pour que l'éventail ne dépasse jamais ±75°
(`fantassin.json` > `skill.max_fan_deg`). Le rappel ramène toutes les lames.

**Fantassin : épée d'énergie affinée (décision du créateur, 2026-11-12).** L'épée est plus fine et plus courte
(`fantassin.json` > `weapon.scale`, environ 1 m au lieu de 1,47 m) ; la lame brille d'elle-même avec un liseré collé
au tranchant et un reflet qui court vers la pointe, au lieu d'un halo épais. La **rallonge d'énergie** (carte et forge,
stat `sword_reach_mult`) ajoute une lame de lumière au bout de l'épée, d'autant plus longue que la portée a augmenté.
Depuis le 2026-11-14 (retour de Juan David : « une sorte de flèche », « différence d'épaisseur ») : c'est une lumière
fine qui prolonge la silhouette de la lame. Elle part là où la pointe d'acier commence à s'effiler, avec la largeur et
l'épaisseur de la lame à cet endroit, et s'effile jusqu'au nouveau bout (`weapon.extension_from`,
`extension_width_ratio`, `assets/shaders/energy_blade.gdshader`). Depuis le 2026-11-23 (épée du splash art, pointe en
biseau) : la rallonge part du milieu de la lame et penche jusqu'à finir dans l'axe de la pointe d'acier (`lean`).
Présentation seulement : la portée de jeu reste `attack.range` × `sword_reach_mult`.

Les maquettes GLB articulées servent aux essais de jeu. Les valeurs initiales sont dans `assets/data/heroes/`.
La validation d’équilibre des rotations, les animations finales et le rendu fidèle aux planches restent à faire.

## Combos avancés (2026-11-14)

> Demande de Juan David (2026-11-14) : de nouveaux combos pour chaque héros (autre ordre de clics, saut puis
> clic ou l'inverse, clics maintenus) ; un saut-clic propre à chaque héros (trois faisaient la même plongée) ;
> Sévère frappe légèrement devant elle au lieu de sous elle. Code : `src/gameplay/player/hero_moves.gd`
> (règles pures testées) et `player.gd` ; réglages : bloc `combos` de chaque fiche `assets/data/heroes/*.json`
> (`data_version` 14). Le clic simple reste instantané : la charge ne commence qu'après `hold_ticks` d'appui continu.

### Règles communes

- **Clic maintenu (charge)** : après `hold_ticks` (16 ticks, 0,27 s) d'appui continu au sol, le coup en cours est
  annulé et la charge commence ; le héros se déplace à `move_factor` de sa vitesse et vise où regarde la caméra.
  Relâché avant `min_ticks` de charge : rien. Relâché après : le coup part, ses valeurs `[min, max]` interpolées par la
  part de charge `r = clamp((t − min_ticks) / (full_ticks − min_ticks), 0, 1)`. Un coup reçu qui étourdit, un dash, un
  saut, la compétence ou l'ultime (quand ils partent vraiment) annulent la charge. La charge n'interrompt jamais un coup
  avant qu'il ait frappé (elle attend sa récupération) et un appui qui a servi à un coup spécial (plongée, piqué,
  percée, bélier) ne devient pas une charge. Les coups chargés en ruée (Estoc, Élan) ne rendent pas invulnérable,
  contrairement à la percée du dash. Repères visuels : anneau au seuil, pulsations au sol, éclair et son
  à la pleine charge ; au hub, bandeaux « CHARGE PRÊTE » et « CHARGE PLEINE ».
- **Clic puis saut** (`jump_cancel`) : un saut au sol pendant un coup du combo de base ou la fenêtre qu'il ouvre joue le
  coup du héros (pas après une percée, une plongée ou un coup chargé). Un clic en l'air pendant la récupération du coup
  part en attaque sautée (clic, saut, clic = Lame montante puis Plongée, Bond puis Chute du rempart…).
- **Finisher « pause »** (`pause_finisher`) : clic, clic au sol, puis un clic une fois la fenêtre de combo normale
  refermée et au plus `pause_max` ticks (40) après la fin du 2e coup. Un rythme régulier garde le finisher normal ;
  une plongée, un dash, une ruée ou une mort entre les deux annulent la variante.
- **Entrées** : l'état « tenu » du clic voyage dans le paquet d'entrées (`InputFrame.held`, ADR-0010) ; la simulation
  reste déterministe et rejouable.

### Par héros

| Héros | Entrée | Coup | Effet |
|---|---|---|---|
| Fantassin | saut + clic | **Estoc plongeant** (refait le 2026-11-24) | Il reste suspendu 9 ticks en armant la lame pointée vers le sol, puis plonge et la plante 0,6 m devant lui. Sous la pointe (rayon 0,8 m) : coup d'estoc direct, 34 dégâts et 1 marque d'Emprise. Autour (2,6 m) : onde de choc, 20. Un ennemi n'est touché qu'une fois ; ouvre le finisher. |
| Fantassin | clic puis saut | **Lame montante** | Taille ascendante devant lui (14), saut ×1,15 : enchaîne sur la Plongée. |
| Fantassin | clic maintenu | **Estoc chargé** | Ruée de 8 à 13 ticks à 30 m/s, 22 à 72 dégâts, 2 marques d'Emprise ; s'il touche, le clic suivant est le finisher. |
| Fantassin | clic, clic, pause, clic | **Moulinet** (renforcé le 2026-11-24) | Finisher en tour complet qui dégage autour de lui : 1,25 × finisher (42,5), rayon 1,3 × portée de la lame, recul 14, 2 marques d'Emprise par ennemi touché (prépare la lame boomerang). Avant : 0,85 × finisher, portée normale, 1 marque — aucun intérêt face au finisher normal (retour de Juan David). |
| Brèche | saut + clic | **Chute du rempart** | Cercle d'impact (inchangé) puis faille en ligne devant lui sur 4,5 m de plus (26 dégâts, recul 18) ; un ennemi pris dans le cercle n'est pas retouché par la faille. |
| Brèche | clic puis saut | **Bond du bélier** | Bond (11 m/s) dans la direction voulue, vers l'avant sans direction ; un saut de repli vers l'arrière reste un saut. |
| Brèche | clic maintenu | **Mur d'acier → Poussée des remparts** | Pendant la charge, coups d'ennemis venus de face (±70°) : −60 % et ni recul ni étourdissement (pas les dégâts sur la durée ni les pièges). Relâché : cône de 3 à 5 m, 18 à 64 dégâts, recul 16 à 32. |
| Sévère | saut + clic | **Frappe céleste** | L'onde des croissants tombe à `forward_offset` (3,2 m) devant elle, dans l'axe de la caméra. |
| Sévère | clic puis saut (élévation) | **Envol de braise** | Couronne de braise sous elle (r 2,6 m, 10 dégâts, recul 10) : outil pour se dégager. |
| Sévère | clic maintenu | **Éventail d'éclats** | 2 éclats, +1 par paire de croissants bonus, 5 au plus (`base_projectiles`, `bonus_per_projectile`, `max_projectiles`), 8° entre deux éclats (`spread_step_deg`). Chaque éclat traverse les ennemis une fois chacun (14 à 28 dégâts) et explose **au premier ennemi touché** (12 à 30 dégâts, rayon 1,5 m, `blast_on_contact`), puis continue sans exploser ; sans ennemi, il explose à 9 m ou contre un mur. Charge longue : dégâts renforcés. Audit des héros 2026-12-05 : avant, jusqu'à 8 éclats serrés sur 18° touchaient tous un boss et explosaient derrière lui (illisible). |
| Demain-9 | saut + clic | **Piqué** (remplace sa plongée, retirée des données) | Coup de pied en diagonale (18 m/s devant, 12 m/s vers le bas). À la touche : rebond, elle peut repiquer (3 fois avant de toucher le sol), +4 dégâts par rebond. Raté : petite récupération. |
| Demain-9 | clic maintenu | **Élan** | Genou volant de 6 à 11 ticks à 28 m/s, 16 à 54 dégâts ; pleine charge : un écho rejoue le trajet 0,4 s plus tard (0,6 × dégâts). |
| Demain-9 | clic, clic, pause, clic | **Talon à retardement** | Le talon frappe puis son écho refrappe la même zone 0,35 s plus tard (0,7 × dégâts). |

Les dégâts chargés utilisent le multiplicateur de dégâts du héros, niveaux et objets compris (v88).

### Critères d'acceptation

- Un clic bref ne déclenche jamais de charge ; une charge relâchée avant son seuil ne frappe pas.
- Chaque héros a un saut-clic différent (Plongée, Chute du rempart et sa faille, Frappe céleste devant Sévère, Piqué).
- Tests : `tests/unit/heroes/hero_moves_rules_test.gd`, `tests/integration/heroes/hero_advanced_combos_test.gd`.
- Captures : `production/qa/evidence/combos-<héros>-*-2026-11-14.png` (`tools/qa/capture_combos.gd`).

## Dependencies

**Amont (GDD écrits)** : Contrôleur du héros (3), Combat & dégâts (5), Stats & modificateurs (4), Objets & raretés (8),
Données (1), Gestion de partie (6).
**Aval** : Boss adaptatifs (13, lisent le style du joueur), Méta-progression (18), HUD (25), Feedback (24), Sons (28),
Objectifs PVP (23) — provisoires.

**Interface proposée (provisoire, à figer par ADR)** : scène `HeroBase` = Contrôleur + `AttackComponent`,
`SkillComponent`, `UltimateComponent`, `PassiveComponent` (ressources configurées par `heroes/<id>.json`) ; signaux
`skill_used`, `ultimate_ready`, `ultimate_used`, `ultimate_charge_changed(value)`, `mark_applied(enemy, count)`,
`marks_ripped(enemy, count)`.

## Tuning Knobs

| Réglage | Valeur | Plage sûre | Effet |
|---|---|---|---|
| Combo 10 / 10 / 22, recul 4 / 4 / 12 | — | ±30 % | Puissance de base |
| Recharge de la lame | 3,5 s | 3 – 6 | Fréquence des lancers |
| Remboursement au rattrapage | 50 % | 25 – 75 % | Récompense du placement |
| Marques : max / durée / dégâts | 3 / 4 s / 12 | 2 – 5 / 3 – 6 / 5 – 12 | Force du passif |
| Réduction de recharge par marque | 0,3 s | 0,1 – 0,5 | Rythme combo ↔ lame |
| Éclat d'Emprise | 10 dégâts, 2 m | — | Satisfaction du « 3 marques » |
| Ultime : lames / distance / dégâts | 8 / 9 m / 18 | 6 – 12 / 6 – 12 / 12 – 25 | Pic de puissance |
| Gains de jauge | 1 / 3 / 5 / 10 / 1 par 5 subis | — | Un ultime toutes les 60 – 90 s |
| Bandes de stats par rôle | tableau | — | Identité des rôles |
| Fenêtre de puissance | [0,95 ; 1,05] | — | Équilibre entre héros |

## Visual/Audio Requirements

**Effets par héros (décision de Juan David, 2026-11-22)** : chaque héros a son propre langage d'effets ; plus aucun
cercle ni éclair générique au sol pour leurs attaques (réservés aux télégraphes ennemis). Fantassin (fait) : énergie
turquoise qui le consume, acier blanc, coupes nettes (`src/vfx/fantassin_fx.gd`, `heroes/fantassin.json` > `vfx`).
Demain-9 passe en **blanc argenté** (n'est plus confondue avec le violet de Brèche). Faits le même jour : Sévère
(braise royale : flammes, braises, fumée, sol roussi — `severe_fx.gd`), Brèche (Faille et pierre : déchirures, pics,
mur de garde — `breche_fx.gd`), Demain-9 (le temps : rémanences, lignes de vitesse, éclats suspendus — `demain_fx.gd`).

- Marques d'Emprise (refaites le 2026-11-25) : 1 à 3 losanges turquoise au-dessus de l'ennemi (blanc froid à 3) et,
  sur son corps, des fissures turquoise qui s'étendent avec les marques, bordées d'une brume froide
  (`fx_emprise_overlay.gdshader`, seulement chez le joueur qui voit ces marques).
- Arrachement : éclair turquoise et brume sur l'ennemi, puis des volutes aspirées vers la poitrine du Fantassin qui les
  dévore ; son de respiration aspirée et de murmure (`fantassin_emprise_rip`). Éclat à 3 marques : explosion
  d'énergie turquoise, choc sourd réverbéré (`fantassin_emprise_burst`).
- Ultime : bref saut, flash, 8 traînées turquoise ; murmures et fond sombre sous la volée de lames.
- Sons du Fantassin (2026-11-25) : une couche discrète de pouvoir (souffles spectraux, murmures, drone, prises réelles
  de l'Oculus Audio Pack) glissée sous chaque son existant, de −12 à −18 dB.
- Jauge pleine : contour de l'icône qui pulse + son court, une seule fois.

## Game Feel

La boucle « marquer → lancer → rattraper » doit devenir un réflexe agréable. Rattraper la lame doit donner un petit
« tac » satisfaisant (flash existant). L'ultime doit donner la sensation de nettoyer l'écran sans être une solution à tout :
les boss et les Élites y survivent.

## UI Requirements

- HUD : icône de compétence avec recharge (existe), **jauge d'ultime** autour d'une icône E, marques visibles sur les ennemis.
- Hub : écran de choix du héros avec rôle, stats en barres relatives et description courte des 4 pièces du kit.

## Cross-References

`design/gdd/controleur-du-heros.md` (actions, direction de lancer ; ajouter `ultimate`), `design/gdd/combat-et-degats.md`
(phases, F1, F7, renvoi), `design/gdd/stats-et-modificateurs.md`, `design/gdd/objets-et-raretes.md` (Boomerang Jumeau,
étiquettes de kit).

## Acceptance Criteria

*Rédigés en mode lean. Tests dans `tests/unit/heroes/` et `tests/integration/heroes/`.*

| # | Couvre | Critère (**Étant donné** / **Quand** / **Alors**) | Type de test |
|---|---|---|---|
| CA-01 | R11 | **Étant donné** `heroes/fantassin.json`, **quand** le héros est créé, **alors** 100 PV, 7 m/s, 10 armure, combo 10/10/22 ; modifier le JSON change le jeu sans toucher au code. | Logique — `test_hero_data.gd` |
| CA-02 | Compétence | **Étant donné** un ennemi sur la trajectoire, **quand** la lame part et revient, **alors** il est touché 2 fois (12 + 12) ; rattrapée, la recharge restante est divisée par 2 ; re-clic → retour immédiat. | Intégration — `test_boomerang.gd` |
| CA-03 | Passif, F3 | **Étant donné** un ennemi touché par 3 coups de combo, **quand** la lame le touche, **alors** 12 + 36 = 48 dégâts, marques à 0, recharge −0,9 s, éclat de 10 dégâts sur un autre ennemi à 1,5 m. | Logique — `test_rust_marks.gd` |
| CA-04 | Passif | **Étant donné** 1 marque, **quand** 4 s passent sans coup, **alors** la marque disparaît ; un 4ᵉ coup de combo ne dépasse pas 3 marques. | Logique — `test_mark_expiry.gd` |
| CA-05 | F2, R4 | **Étant donné** une jauge à 0, **quand** le héros touche 20 fois, tue 10 ennemis et interrompt 1 fois, **alors** la jauge vaut 60 ; elle est conservée à la mort et à 0 en début de partie. | Logique — `test_ult_charge.gd` |
| CA-06 | Ultime | **Étant donné** une jauge pleine, **quand** on appuie sur E, **alors** 0,3 s de préparation visible, 0,5 s d'invulnérabilité, 8 lames, un ennemi à 5 m touché à l'aller et au retour (2 × 18) et ses marques arrachées ; jauge à 0 ; les coups de l'ultime ne remplissent pas la jauge. | Intégration — `test_ultimate.gd` |
| CA-07 | R1 | **Étant donné** l'action `ultimate` remappée sur F, **quand** on appuie sur F avec la jauge pleine, **alors** l'ultime part ; E ne fait plus rien. | Intégration — `test_ult_remap.gd` |
| CA-08 | R3, R4 | **Étant donné** un héros étourdi, **quand** il appuie sur clic droit ou E, **alors** rien ne part et rien n'est consommé. | Logique — `test_kit_stun.gd` |
| CA-09 | F1, R7 | **Étant donné** chaque fiche de héros des données, **quand** l'outil d'équilibrage calcule P, **alors** P ∈ [0,95 ; 1,05] (bonus de contrôle inclus) ; sinon le test échoue et nomme le héros. | Logique — `test_hero_power_band.gd` |
| CA-10 | R6 | **Étant donné** chaque fiche de héros, **quand** on la valide, **alors** ses stats sont dans les bandes de son rôle. | Logique — `test_role_bands.gd` |
| CA-11 | R8 | **Étant donné** le Boomerang Jumeau, **quand** on lance la lame sur 3 ennemis marqués en éventail, **alors** chaque lame arrache seulement les marques des ennemis qu'elle touche. | Intégration — `test_twin_passive.gd` |
| CA-12 | Edge coop | **Étant donné** 2 Fantassins, **quand** A marque un ennemi et que la lame de B le touche, **alors** les marques de A restent et B ne fait que ses dégâts de base. | Logique — `tests/integration/coop/coop_player_slots_test.gd` (plan multijoueur E07) |

**Classement** : 8 **Logique** et 4 **Intégration**, tous bloquants pour le MVP (CA-12 en attente jusqu'à l'Alpha).
Effets visuels et sonores : captures et test de jeu.

## Historique des réglages de `assets/data/heroes/roles.json` (2026-12-10, audit AAA constat 25)

Les champs `_doc` / `_<clé>` de ces fichiers ne gardent qu'une ligne par réglage (ce que c'est, l'unité, le sens). Le texte long d'avant, qui mêlait explication et historique des audits, est conservé ici tel quel, à raison d'une entrée par champ (fichier et chemin dans le JSON, puis l'ancien texte). Aucune valeur de réglage n'a changé.

- **`heroes/roles.json` `damage_profile/_doc`** : Profil de dégâts par rôle (décision de Juan David, 2026-12-02 : « il est normal que tous les persos ne fassent pas les mêmes dégâts […] il y a un vrai juste milieu à avoir »). Rapports au héros de référence (power.reference_hero) des DPS mesurés au banc d'essai (heroes/<id>.json > balance > measured) : boss = cible unique, wave = groupe et vague. [min, max]. Un rôle absent n'a pas encore de profil. solo_boss_floor_mult : en solo, aucun héros ne met plus de ce multiple de la durée maximale visée pour tuer un boss (GDD Boss scriptés F1).
- **`heroes/roles.json` `power/_doc`** : INDICATIF depuis le 2026-12-02 (décision de Juan David : le profil de dégâts par rôle et le plancher solo font la règle ; F1 est calculé et affiché, sans bloquer, en attendant des parties à la main). F1 : P = (EHP / EHP_ref)^ehp_weight × (DPS / DPS_ref)^dps_weight × (vitesse / reference_speed)^speed_weight × (1 + C). EHP suit Combat F1 (armure). DPS = combo enchaîné sans pause + compétence (balance.skill_hits_per_cast × dégâts + balance.skill_bonus_per_cast) / recharge, critique moyen inclus.

## Open Questions

1. **Bonus de contrôle dans F1** : comment chiffrer recul, étourdissements et soins pour les Remparts et Soutiens ?
   Proposition : 1 s d'étourdissement par 10 s = +0,05 de score. À valider avec le 2ᵉ héros.
2. Héros 2 (Vertical Slice) : quel rôle pour contraster le plus avec le Fantassin ? Proposition : un **Tireur** ou un
   **Assassin**.
3. La jauge d'ultime doit-elle se vider en partie à la mort en PVP (pour éviter de « garder » l'ultime) ?
4. Noms et ton des répliques du héros (sarcasme) : à écrire avec le système Sons (28).

## Historique des réglages de `heroes/fantassin.json` (2026-12-10, audit AAA constat 25)

Les champs `_doc` / `_<clé>` de `assets/data/heroes/fantassin.json` ne gardent qu'une ligne par réglage (ce que c'est, l'unité, le sens). Le texte long d'avant, qui mêlait explication et historique des audits, est conservé ici tel quel, à raison d'une entrée par champ (chemin dans le JSON, puis l'ancien texte). Aucune valeur de réglage n'a changé.

- **`attack/_doc_audit`** : Audit des héros 2026-12-05 : 10/10/34 → 12/12/30, même total (54) et même DPS ; le coup 1 tue le Pétard (12 PV) qui survivait puis explosait au contact.
- **`plunge/_doc`** : Estoc plongeant (saut + clic, refait le 2026-11-24) : le Fantassin plonge lame pointée vers le sol et la plante devant lui. stab_* = coup d'estoc sous la pointe (stab_offset m devant lui, rayon stab_radius) : dégâts directs stab_damage et stab_rust_marks marques de Rouille. damage / radius = onde de choc autour de lui pour les autres ennemis (un ennemi n'est touché qu'une fois). windup_ticks = suspension en l'air pendant qu'il arme l'estoc (il monte encore de windup_rise m/s), avant la chute à fall_speed. Sans stab_radius ni windup_ticks : ancienne plongée (chute immédiate, zone seule).
- **`plunge/_doc_audit`** : Audit des héros 2026-12-05 : saut + estoc + finisher battait le combo (59 à 74 DPS contre 47,6). Estoc 34 → 26, récupération 14 → 18 ; Lame montante seulement dans la fenêtre d'enchaînement (window_only).
- **`ultimate/_doc_audit`** : Audit des héros 2026-12-05 : 18 → 30 par passage (72-144 → 120-240 sur un boss) ; l'éclat d'Emprise ne donne gain_burst que s'il touche un autre ennemi.
- **`combos/_doc`** : Combos avancés (2026-11-14, GDD Héros & compétences > Combos avancés). Durées en ticks (60 par seconde). charge = clic maintenu : la charge commence après hold_ticks d'appui, le coup part au relâchement après au moins min_ticks de charge (sinon rien), pleine charge à full_ticks ; une paire [min, max] s'interpole selon la charge. jump_cancel = saut pendant le combo (coup en cours ou fenêtre de combo ouverte). pause_finisher = clic, clic, puis un clic entre pause_min et pause_max ticks après la fin du 2e coup.
- **`combos/jump_cancel/_doc_finisher`** : Nouveau combo (audit des héros 2026-12-05, §3.2 n° 5) : sauter pendant la récupération d'un finisher qui a touché lance la Lame montante à finisher_mult × dégâts (14 × 1,5 = 21). Les coups 1 et 2 gardent la règle window_only.
- **`combos/pause_finisher/_doc`** : Moulinet, renforcé le 2026-11-24 (retour de Juan David : « je ne vois pas l'intérêt de ce coup ») : c'est le coup qui dégage autour du héros et prépare la lame boomerang. damage_mult × dégâts du finisher, sur un tour complet de rayon portée × radius_mult ; rust_marks marques de Rouille par ennemi touché (1 pour un coup normal). Avant : 0,85 × finisher, portée normale, 1 marque.
- **`combos/dash_catch/_doc`** : Rattrapage en dash (audit des héros 2026-12-05, §3.2 n° 1) : dasher à moins de radius m de sa lame en vol la rattrape (même remise de recharge que skill.catch_refund, sans le bonus de rappel) et ouvre le finisher (une lame en vol depuis moins de min_flight_s s ne compte pas : lancer puis dash collé) : le clic suivant, pendant le dash ou dans les finisher_ticks ticks, est le 3e coup du combo.
- **`combos/plunge_devour/_doc`** : Estoc dévorant (audit des héros 2026-12-05, §3.2 n° 2) : l'estoc plongeant dont la pointe touche un ennemi portant au moins min_marks marques d'Emprise les arrache comme la lame (passive.rip_damage_per_mark par marque, éclat à 3), sans réduire la recharge de la lame.
- **`combos/spin_throw/_doc`** : Moulinet-Lame (audit des héros 2026-12-05, §3.2 n° 3) : lancer la lame pendant les ticks actifs du Moulinet, ou dans les late_ticks ticks qui suivent (tolérance), la lance en cercle : blades lames réparties sur 360°, damage_mult × dégâts de la lame, portée range m.
- **`combos/armed_thrust/_doc`** : Estoc chargé armé (audit des héros 2026-12-05, §3.2 n° 4) : relâcher l'Estoc chargé pendant la fenêtre de rappel (skill.return_cut_ticks après une lame rappelée et rattrapée) multiplie le bonus de rappel par bonus_mult (6 → 12) et rend la ruée invulnérable sur ses invulnerable_ticks premiers ticks. Rappeler la lame ne coupe plus la charge.
- **`balance/measured/_doc`** : Mesure en jeu au banc d'essai (tools/balance/banc_mannequins.gd, 2026-12-02, niveau 1 sans objet, bot sans ultime) : DPS sur une cible au gabarit du Contremaître (boss_dps_l1, réparti entre combo et compétence ou passif : boss_melee / boss_skill) et moyenne d'un groupe serré et d'une vague étalée de 8 mannequins (wave_dps_l1). Recale le modèle des tests (balance_model.gd > calibration) et vérifie le profil de rôle (roles.json > damage_profile). À relancer après tout changement de kit.
- **`weapon/_doc`** : Épée d'énergie (présentation seulement, la portée de jeu est attack.range). scale : [largeur, longueur, épaisseur] appliquée au modèle wpn_epee_fantassin.glb (épée du splash art refaite le 2026-11-23 à sa taille réelle : 1,38 m dont 1,02 m de lame, 17 cm de large, pointe en biseau ; l'échelle reste à 1). glow_rest : émission de la lame au repos. model_blade (2026-11-27) : true = garde l'épée du modèle v22 (chr_fantassin_anim.glb, 1,05 m, sa propre matière) au lieu de wpn_epee_fantassin.glb, scale ignoré ; model_glow_rest = émission de sa lame au repos (6 dans le GLB) ; false = retour à l'épée d'énergie. Rallonge d'énergie (lame de lumière qui prolonge la lame) : longueur au-delà de la pointe = (sword_reach_mult − 1) × attack.range × extension_per_reach (m) ; elle part à extension_from de la hauteur du modèle (0 = bas de la poignée, 1 = pointe : là où la pointe commence à s'effiler) avec la largeur de la lame à cet endroit × extension_width_ratio.
- **`cape/_doc`** : Cape vivante (2026-11-27, src/gameplay/player/cape_vivante.gd), présentation seule, sans effet sur la partie. Vraie cape v27 en volume (GLB chr_fantassin_anim.glb, tools/blender/fantassin_refonte/v27/v27_cape.py + tools/art/cape_fantassin_glb.py) : 3 chaînes de 4 os (bone_format % [chaîne, rang]) simulées par SpringBoneSimulator3D (Godot 4.7) dans le repère du monde. stiffness = retour vers la pose de repos, joint_stiffness = raideur par articulation de la racine au bout (remplace stiffness), drag = amortissement (0 à 1), gravity = pesanteur (m/s²), radius = rayon de collision des articulations (m), end_length = longueur du bout virtuel après le dernier os (m). collisions = capsules du segment os bone -> os to (têtes d'os au repos), radius (m), back = décalage vers l'arrière (m). flutter : force extérieure = -vitesse × drag_per_speed + rafale latérale sinusoïdale (gust_hz, amplitude idle_gust au repos -> run_gust à full_speed m/s, phase au hasard cosmétique) + run_lift vers le haut à la course. teleport_m = saut de position (m) au-delà duquel la simulation est remise au repos. enabled false = cape figée au repos.
- **`poses/_doc`** : Poses fabriquées à partir de cibles (src/gameplay/player/pose_builder.gd, 2026-11-24), présentation seulement. plunge = estoc plongeant : dive pendant la chute (lame pointée vers le sol, à deux mains, jambes repliées), plant à l'atterrissage (lame plantée, un genou à terre). Distances en mètres, angles en radians (pitch positif = penché en avant). hips_up / hips_forward = déplacement du bassin ; grip_forward / grip_up = poignée par rapport au haut du torse ; blade_forward = inclinaison de la pointe vers l'avant ; back_leg = jambe droite, front_leg = jambe gauche (forward, up = pied par rapport à la hanche ; knee_* = sens du genou ; toe_* = sens des orteils).
- **`poses/kit/_doc`** : Clips dédiés du modèle Tripo (audit AAA 2026-12-09, constat 9 ; hero_animator.gd, hero_flinch.gd), présentation seulement : aucun clip n'est accéléré ni ralenti pour simuler un geste. heavy_knockback = recul (m/s) à partir duquel un coup reçu joue la garde brisée (hit_heavy) au lieu du coup de face ; un coup plus léger penche le buste à l'opposé de l'attaquant (flinch_deg degrés au plus, montée flinch_rise_s s, retour flinch_decay_s s ; de côté : side_share de l'angle en roulis). land_min_fall_speed = vitesse de chute (m/s) sous laquelle la réception n'est pas jouée ; land_lock_moving_s = durée de la réception si le héros court déjà (au-delà, la course reprend) ; tail_cancel = la fin d'un geste (après la durée du coup en jeu) s'efface dès que le héros se déplace.
- **`poses/rest/_doc`** : Repos du Fantassin (2026-11-27, hero_animator.gd > _rest) : idle ancré « posture/idle » (assets/animations/fantassin_posture.res, fabriqué par tools/art/fabriquer_posture_fantassin.gd). Après delay_s secondes d'immobilité au sol (tirage entre min et max, hasard cosmétique Rng.cosmetic, sans effet sur la partie), une variante d'attente au hasard selon son poids, jamais deux fois la même de suite, puis retour à l'idle. Toute action l'interrompt. blend_in_s / blend_out_s = fondus vers et depuis la variante (s). Poids 0 = variante coupée ; variants vide = idle seul. 2e passe (2026-11-27, « la pose est trop sérieuse ») : idle animé (rebond sur les appuis, épée qui se balance, tête qui penche), délai raccourci (variantes plus fréquentes), lancer plus fréquent, trois variantes ludiques : idle_epaule (épée sur l'épaule, tapote en sifflotant), idle_danse (petit saut sur place, « ta-da »), idle_poignet (tour de lame au poignet dans un sens puis dans l'autre, finit en garde).
- **`sfx/_doc`** : Sons d'attaque propres au Fantassin (2026-11-23, événements de assets/data/audio.json, montés par tools/audio/build_attack_sfx.py). swing = souffle de la lame à chaque coup de combo et au coup de dash, finisher = 3e coup (souffle + lame sur la dalle), spin = Moulinet (double souffle tournant), blade_throw / blade_catch = lancer et réception de la lame boomerang, dash = dash, impact = coup qui touche un ennemi, thrust = Estoc chargé, plunge = attaque en l'air, ult_windup / ult_release = Tempête de ferraille. Une clé absente rend le son commun.
- **`vfx/_doc`** : Effets du Fantassin refaits le 2026-11-22 (src/vfx/fantassin_fx.gd) : entailles d'énergie turquoise qui se tracent, dalles fendues, poussière de pierre, éclats d'énergie ; plus aucun cercle au sol. slash.<nature> : width = largeur de l'entaille (m), life_s = durée, sweep_part = part de la vie où la tête parcourt l'arc, sparks = éclats d'acier. gash = fente au sol, dust = bouffées de poussière, rust = arrachement et éclat de rouille, ultimate = Tempête de ferraille.
- **`vfx/slash_aaa/_doc`** : Entailles AAA (2026-11-23, src/vfx/fantassin_fx.gd > slash_aaa) : lame d'énergie en volume (width = largeur radiale, thickness = épaisseur, m), traîne (trail_width, trail_energy, trail_opacity), distorsion de l'air (part de l'écran), étincelles et braises (nombre par entaille), lumière brève sur la tête. style = "peint" rend l'ancien ruban plat du 2026-11-22 pour comparer. Affinées le 2026-11-24 (retour de Juan David : « assez énorme »). reach_growth : l'entaille s'élargit et s'épaissit avec la portée gagnée (augments) — part de la croissance de portée reportée sur width, thickness et trail_width (0 = taille fixe, 1 = proportionnel), plafonnée à reach_growth_max.
- **`vfx/plunge_aaa/_doc`** : Estoc plongeant AAA (2026-11-24) : traîne d'énergie sous la lame pendant la chute (dive_length m, depuis dive_from_up au-dessus des pieds, dive_forward devant), geyser d'énergie le long de la lame plantée (geyser_height), braises et éclat. width / thickness / energy… comme thrust_aaa.
- **`vfx/boomerang/_doc`** : Lame boomerang AAA (2026-11-24) : la lame vole inclinée de bank_deg degrés (à plat, elle n'était qu'un trait depuis la caméra) ; croissants d'énergie en volume qui tournent avec elle (arcs, radius, half_deg, width, thickness en m et degrés), braises semées en vol, entaille du lancer (throw_*), éclat au demi-tour (turn_*) et à la réception (catch_*).
- **`vfx/emprise/_doc`** : Emprise (2026-11-25, passif du Fantassin Consumé, src/vfx/fantassin_fx.gd > emprise_rip / emprise_burst et src/gameplay/player/rust_marks.gd). Marques : fissures turquoise sur l'ennemi (overlay_*, shader fx_emprise_overlay) ; arrachage : éclair, brume, volutes aspirées vers la poitrine du Fantassin (wisp_*, plafond wisps_max en vol à la fois) ; éclat à 3 marques en énergie.
- **`look/_doc`** : Rendu du modèle (src/core/toon.gd, rendu peint façon LoL, sans contour) : brightness multiplie la texture, glow l'éclat des détails lumineux peints (texture d'émission). Direction artistique (audit AAA 2026-12-09, constat 5, design/art/planche-direction.md) : tint = teinte commune des 4 héros (lumière du monde, légèrement chaude), saturation = saturation de la texture d'albédo (1 = telle quelle), roughness_scale / metallic_scale = multiplicateurs des cartes rugosité / métal cuites, rim / rim_tint = liseré du matériau (rim_tint bas : il prend la couleur de la lumière, donc l'accent), accent = couleur du contre-jour qui n'éclaire que le héros (src/vfx/hero_accent.gd, feedback.json > hero_accent), accent_energy = son multiplicateur.
- **`entrance/_doc`** : Arrivée sur l'arène, mort, réapparition et relève (refonte squelettique 2026-11-25 : src/gameplay/player/hero_entrance.gd, hero_sequence.gd, entrance_rules.gd) : présentation seule, le corps n'est jamais mis à l'échelle. poses = poses nommées ({clip, at} image d'un clip ; {proc} pose fabriquée ; {base, ops} retouchée : hips/turn/limb/aim, repère du corps x droite y haut z devant, m et degrés). <phase>.keys = poses clés du squelette (t en s ; pose, ou clip joué de from à to ; ease linear|in|out|inout|snap ; blend en s). offset = décalage du corps (up, back en m) pendant une chute, une émergence ou une glissade seulement. walls = remparts de Brèche (spread 0 repliés à 1 déployés, drop 1 = au sol). arrival.lock_s = durée sans commandes (s, < prep_time). from + time_scale + offset_factor = reprend une autre phase en plus court. cancel_from = fraction après laquelle bouger rend la main (arrivée, réapparition, relève). wait_loading_max_s = attente max (s) de l'arrivée tant que l'écran de chargement couvre l'arène. blend_in = fondu d'entrée (s). fx = effets à l'instant at (0 à 1). color = teinte des effets.
- **`entrance/camera/_doc`** : Plans de caméra des séquences (feedback.json > sequence_camera > _doc). Arrivée : plan bas de face vers le ciel, la caméra suit la chute en descendant, poussée et secousse à l'impact, puis orbite de face vers le dos pendant qu'il se relève ; raccord à la fin du verrou.

## Historique des réglages de `heroes/severe.json` (2026-12-10, audit AAA constat 25)

Les champs `_doc` / `_<clé>` de `assets/data/heroes/severe.json` ne gardent qu'une ligne par réglage (ce que c'est, l'unité, le sens). Le texte long d'avant, qui mêlait explication et historique des audits, est conservé ici tel quel, à raison d'une entrée par champ (chemin dans le JSON, puis l'ancien texte). Aucune valeur de réglage n'a changé.

- **`skill/_doc_audit`** : Audit des héros 2026-12-05 : une pulsation de 32 tuait Faucheur, Tireur et Pétard. Pulsation 20, rayon 3,2 → 3,6 ; détonation = detonation_damage + detonation_per_pulse × pulsations déjà tombées (65 / 90 / 115 après 1 / 2 / 3). Maximum 3 × 20 + 115 = 175 (166 avant), Sceau laissé seul 80 (128 avant).
- **`ultimate/_doc_audit`** : Audit des héros 2026-12-05 : 82 → 95, préparation 1,0 → 0,7 s (1 s d'attente pour 82 décevait sur un boss).
- **`passive/braise/_doc`** : Audit des héros 2026-12-05 : le passif était vide (GDD règle 5). Chaque croissant qui touche (et chaque projectile dont l'étiquette est dans from_tags) pose 1 braise sur la cible, max_stacks au plus, pendant duration s (relancée). La détonation du Sceau consomme les braises des ennemis qu'elle touche : damage_per_stack par braise (× skill_damage_mult, étiquette braise_royale). Sur un boss : +30 par détonation, environ +8 DPS.
- **`animation_bank/_doc`** : Prototype du 2026-12-03 : clips pro reciblés depuis Quaternius UAL (CC0) par tools/art/recibler_ual_severe.gd, à la place des clips écrits à la main (tools/blender/severe_motion.py). enabled = false : retour aux clips d'origine. clips : clé du profil de roster_animator.gd (idle, combo, charge, skill, ultimate, hit, death…) -> nom du clip dans la bibliothèque. Lévitation, élévation, dash et plongeon gardent leurs clips propres (aucun équivalent dans la banque), l'ultime aussi (Couronne, validée par Juan David le 2026-12-05). Combo : lancers alternés main gauche, main droite, puis « Explosion » (bras levés puis frappe des deux bras) ; clic droit tenu : « Incantation », bras levé (tools/art/composer_severe.gd).
- **`poses/kit/_doc`** : Clips dédiés du modèle Tripo (audit AAA 2026-12-09, constat 9 ; roster_animator.gd > KIT_CLIPS, hero_flinch.gd), présentation seulement : aucun clip n'est accéléré ni ralenti pour simuler un geste, fenêtres de dégâts et timings de jeu inchangés. lead_s = délai (s) entre un effet immédiat (compétence, relâchement de charge, coup en dash, coup sauté) et l'impact du clip ; skill_hold_s / ultimate_hold_s / hit_hold_s / hit_heavy_hold_s = durées (s) pendant lesquelles ces gestes gardent la main avant que la locomotion la reprenne (tail_cancel : la fin du clip s'efface dès que le héros se déplace). heavy_knockback = recul (m/s) à partir duquel un coup reçu joue le gros coup (hit_heavy) ; un coup plus léger penche le buste à l'opposé de l'attaquant (flinch_deg degrés au plus, montée flinch_rise_s s, retour flinch_decay_s s ; de côté : side_share de l'angle en roulis). land_min_fall_speed = vitesse de chute (m/s) sous laquelle la réception n'est pas jouée ; land_lock_moving_s = durée de la réception si le héros court déjà.
- **`combos/_doc`** : Combos avancés (2026-11-14, GDD Héros & compétences > Combos avancés). Durées en ticks (60 par seconde). charge = clic maintenu : la charge commence après hold_ticks d'appui, le coup part au relâchement après au moins min_ticks de charge (sinon rien), pleine charge à full_ticks ; une paire [min, max] s'interpole selon la charge. jump_cancel = saut pendant le combo (coup en cours ou fenêtre de combo ouverte). pause_finisher = clic, clic, puis un clic entre pause_min et pause_max ticks après la fin du 2e coup.
- **`combos/charge/_doc_audit`** : Audit des héros 2026-12-05 (Sévère, priorité 1) : éclats = base_projectiles + floor(croissants bonus / bonus_per_projectile), au plus max_projectiles ; spread_step_deg entre deux éclats ; chaque éclat explose au premier ennemi touché (blast_on_contact) puis continue sans explosion. Avant : jusqu'à 8 éclats serrés sur 18° qui touchaient tous un boss (389 DPS).
- **`combos/seal_carry/_doc`** : Sceau porté (audit des héros 2026-12-05, §3.2 n° 1) : la Comète (attaque en dash) dont la ruée traverse le Sceau posé l'entraîne de distance m dans sa direction (une fois par Comète).
- **`combos/burning_return/_doc`** : Retour brûlant (audit des héros 2026-12-05, §3.2 n° 2) : un croissant qui revient et entre dans le Sceau (venu de l'extérieur) lui prend une pulsation (le Sceau en perd une) et brûle chaque ennemi qu'il croise sur la fin de son retour : damage (même valeur qu'une pulsation, skill.damage = 20) × skill_damage_mult, une fois par ennemi.
- **`combos/ignited_shards/_doc`** : Éclats enflammés (audit des héros 2026-12-05, §3.2 n° 3) : un éclat de l'Éventail qui passe à moins de radius m d'un croissant posé (PARKED) s'enflamme : dégâts et explosion × damage_mult, et il explose au premier contact au lieu de traverser.
- **`balance/measured/_doc`** : Mesure en jeu au banc d'essai (tools/balance/banc_mannequins.gd, 2026-12-02, niveau 1 sans objet, bot sans ultime) : DPS sur une cible au gabarit du Contremaître (boss_dps_l1, réparti entre combo et compétence ou passif : boss_melee / boss_skill) et moyenne d'un groupe serré et d'une vague étalée de 8 mannequins (wave_dps_l1). Recale le modèle des tests (balance_model.gd > calibration) et vérifie le profil de rôle (roles.json > damage_profile). À relancer après tout changement de kit.
- **`orbit/_doc`** : Croissants au repos (inspiration : lames d'Irelia). Ils se suivent en chaîne à `gap` radians sur un motif qui change toutes les `pattern_time` s (fondu `blend_time`). Motif : ellipse `radius` [côté, avant] à `height` m, ondulation `wave` [amplitude, fréquence], `lobes` 2 = huit, inclinaison `tilt_deg`. L'ensemble tourne lentement à `spin` rad/s. Repère du modèle : origine aux pieds. Taille des croissants : size_first (les deux premiers), size_extra (les suivants).
- **`look/_doc`** : Rendu du modèle (src/core/toon.gd, rendu peint façon LoL, sans contour) : brightness multiplie la texture, glow l'éclat des détails lumineux peints (texture d'émission). Direction artistique (audit AAA 2026-12-09, constat 5, design/art/planche-direction.md) : tint = teinte commune des 4 héros (lumière du monde, légèrement chaude), saturation = saturation de la texture d'albédo (1 = telle quelle), roughness_scale / metallic_scale = multiplicateurs des cartes rugosité / métal cuites, rim / rim_tint = liseré du matériau (rim_tint bas : il prend la couleur de la lumière, donc l'accent), accent = couleur du contre-jour qui n'éclaire que le héros (src/vfx/hero_accent.gd, feedback.json > hero_accent), accent_energy = son multiplicateur.
- **`sfx/_doc`** : Sons d'attaque propres à Sévère (2026-11-24, événements de assets/data/audio.json, remontés en « feu magique » par tools/audio/build_severe_sfx.py : flamme accordée, cloche de verre en ré mineur, scintillements). swing = lancer d'un croissant (combo), finisher = croissants qui s'écartent, impact = croissant qui touche, thrust = Éventail d'éclats (coup chargé), plunge = Frappe céleste (attaque aérienne), ult_windup / ult_release = Couronne ardente. Une clé absente rend le son commun.
- **`vfx/_doc`** : Effets de Sévère refaits le 2026-11-22 (src/vfx/severe_fx.gd) : braise royale. Langues de flamme, braises qui montent (particules GPU), fumée sombre, sol roussi au bord rongé ; plus aucun anneau au sol. eruption = onde de l'attaque aérienne et détonation du sceau ; seal = Sceau de braise ; ultimate = Couronne ardente (front_step : une rangée de flammes tous les front_step m de la vague).
- **`vfx/seal_light/_doc`** : Lumière tenue du Sceau de braise (clic droit ; demande de Juan David du 2026-12-08 : la lumière suit ce qui se passe à l'écran). src/vfx/seal_light.gd, posée par SevereFx.seal_light. energy : lueur des braises posées ; energy_per_pulse : chauffe à chaque pulsation tombée (comme la détonation) ; cast_kick : jaillissement avec la colonne de la pose ; pulse_kick : claquement avec les langues de feu de chaque pulsation, retombé au tiers en pulse_decay_s s ; flicker : vacillement relatif des flammes à flicker_hz ; range_mult × rayon du sceau = portée (m) ; height : hauteur au-dessus du sol (m) ; core_mix : part de jaune pâle dans l'orange de feu ; fade_s : refroidissement quand le sceau s'éteint ; photo_mult : à-coups en mode photosensible (sans vacillement) ; min_quality : qualité d'effets minimale (0 basse, 1 moyenne, 2 haute).
- **`vfx/aaa/_doc`** : Attaques AAA de Sévère (2026-11-24, GDD feedback-et-juice § Attaques AAA, src/vfx/severe_fx.gd). style = "aaa" par défaut ; "peint" rend les effets du 2026-11-22 pour comparer. Flammes EN VOLUME (langues tordues, shader fx_fire_volume, rampe rouge sombre → orange → jaune pâle), traînes en tube (fx_trail.gd) sur les croissants, les éclats et le dash, croissant de feu en volume au finisher, comète à l'attaque en dash, éruption avec onde de choc à l'attaque aérienne et au sceau, couronne de pointes de feu au-dessus de sa tête à l'ultime. Aucun anneau ni éventail coloré au sol. Tailles en m, durées en s.
- **`vfx/aaa/ult_camera/_doc`** : Plan d'ultime (2026-11-25, demande de Juan David) : pendant la préparation la caméra se resserre (zoom_fov_deg degrés, zoom_distance m) et l'image se pince vers elle (pinch_barrel, vignette_in) ; à la frappe elle est éjectée plus large que la normale (snap_fov_deg, snap_distance) en snap_s s puis revient en settle_s s, avec un coup de lentille (punch_barrel, onde wave_strength jusqu'à wave_reach, séparation des couleurs aberration) qui retombe en punch_s s. Caméra locale seulement, mis à l'échelle par la secousse des options (0 = rien).
- **`entrance/_doc`** : Arrivée sur l'arène, mort, réapparition et relève (refonte squelettique 2026-11-25 : src/gameplay/player/hero_entrance.gd, hero_sequence.gd, entrance_rules.gd) : présentation seule, le corps n'est jamais mis à l'échelle. poses = poses nommées ({clip, at} image d'un clip ; {proc} pose fabriquée ; {base, ops} retouchée : hips/turn/limb/aim, repère du corps x droite y haut z devant, m et degrés). <phase>.keys = poses clés du squelette (t en s ; pose, ou clip joué de from à to ; ease linear|in|out|inout|snap ; blend en s). offset = décalage du corps (up, back en m) pendant une chute, une émergence ou une glissade seulement. walls = remparts de Brèche (spread 0 repliés à 1 déployés, drop 1 = au sol). arrival.lock_s = durée sans commandes (s, < prep_time). from + time_scale + offset_factor = reprend une autre phase en plus court. cancel_from = fraction après laquelle bouger rend la main (arrivée, réapparition, relève). wait_loading_max_s = attente max (s) de l'arrivée tant que l'écran de chargement couvre l'arène. blend_in = fondu d'entrée (s). fx = effets à l'instant at (0 à 1). color = teinte des effets.
- **`entrance/camera/_doc`** : Plans de caméra des séquences (feedback.json > sequence_camera > _doc). Arrivée : grande grue qui descend lentement avec elle, de face, dans la braise qui monte ; la caméra tourne autour d'elle vers son dos pendant qu'elle se pose, puis raccord.

## Historique des réglages de `heroes/breche.json` (2026-12-10, audit AAA constat 25)

Les champs `_doc` / `_<clé>` de `assets/data/heroes/breche.json` ne gardent qu'une ligne par réglage (ce que c'est, l'unité, le sens). Le texte long d'avant, qui mêlait explication et historique des audits, est conservé ici tel quel, à raison d'une entrée par champ (chemin dans le JSON, puis l'ancien texte). Aucune valeur de réglage n'a changé.

- **`skill/_doc_audit`** : Audit des héros 2026-12-05 : stock = coup reçu AVANT garde et armure × impact_conversion (0,6), plafond 40 (avant : dégâts finaux × 2, plafond 32, soit 6 à 16 par coup). auto_throw : la garde qui expire avec un stock relance les remparts au lieu de le jeter. guard_move_mult : vitesse en garde ; on ne frappe plus au combo en garde (la garde n'est plus gratuite).
- **`skill/_doc_parry`** : Parade de base (audit des héros 2026-12-05) : un vrai coup encaissé moins de parry_window_s s après la pose de la garde remplit le stock (impact_cap) et étourdit l'attaquant parry_stun_s s. L'augment Parade parfaite élargit la fenêtre (perfect_guard_time, la plus grande des deux compte).
- **`ultimate/_doc_audit`** : Audit des héros 2026-12-05 : 76 → 90 (1,3 % des PV du Contremaître) ; stock_ratio : le stock de garde s'ajoute à la vague au lieu d'être jeté (Citadelle chargée ajoute encore citadel_stock_mult par-dessus).
- **`poses/kit/_doc`** : Clips dédiés du modèle Tripo (audit AAA 2026-12-09, constat 9 ; roster_animator.gd > KIT_CLIPS, hero_flinch.gd), présentation seulement : aucun clip n'est accéléré ni ralenti pour simuler un geste, fenêtres de dégâts et timings de jeu inchangés. lead_s = délai (s) entre un effet immédiat (compétence, relâchement de charge, coup en dash, coup sauté) et l'impact du clip ; skill_hold_s / ultimate_hold_s / hit_hold_s / hit_heavy_hold_s = durées (s) pendant lesquelles ces gestes gardent la main avant que la locomotion la reprenne (tail_cancel : la fin du clip s'efface dès que le héros se déplace). heavy_knockback = recul (m/s) à partir duquel un coup reçu joue le gros coup (hit_heavy) ; un coup plus léger penche le buste à l'opposé de l'attaquant (flinch_deg degrés au plus, montée flinch_rise_s s, retour flinch_decay_s s ; de côté : side_share de l'angle en roulis). land_min_fall_speed = vitesse de chute (m/s) sous laquelle la réception n'est pas jouée ; land_lock_moving_s = durée de la réception si le héros court déjà.
- **`combos/_doc`** : Combos avancés (2026-11-14, GDD Héros & compétences > Combos avancés). Durées en ticks (60 par seconde). charge = clic maintenu : la charge commence après hold_ticks d'appui, le coup part au relâchement après au moins min_ticks de charge (sinon rien), pleine charge à full_ticks ; une paire [min, max] s'interpole selon la charge. jump_cancel = saut pendant le combo (coup en cours ou fenêtre de combo ouverte). pause_finisher = clic, clic, puis un clic entre pause_min et pause_max ticks après la fin du 2e coup. plunge_line = faille en ligne devant lui à la réception de la Chute du rempart, de la limite du cercle de plongée jusqu'à length m plus loin. front_block = part des dégâts frontaux retirée pendant la charge.
- **`combos/riposte/_doc`** : Riposte de faille (audit des héros 2026-12-05, §3.2 n° 1) : relancer les remparts dans les window_s s qui suivent un coup encaissé en garde (lecture retenue du « coup parfait » : tout coup reçu en garde, sans l'augment Parade parfaite). Les deux remparts traversent (chacun touche une fois : 2 touches sur une cible, étiquette remparts_charges) et étourdissent stun_s s.
- **`combos/armored_ram/_doc`** : Bélier blindé (audit des héros 2026-12-05, §3.2 n° 2) : un dash en garde consomme la garde ; un stock de garde non nul arme l'onde d'arrivée du Bélier (comme un clic pendant le dash) et s'y ajoute × stock_mult.
- **`combos/charged_rupture/_doc`** : Rupture chargée (audit des héros 2026-12-05, §3.2 n° 3) : un clic dans les window_ticks ticks qui suivent une Poussée des remparts relâchée à pleine charge lance aussitôt la Rupture (finisher), sans les coups 1 et 2 ni la récupération de la Poussée.
- **`combos/rupture_anchor/_doc`** : Ancre de rempart (audit des héros 2026-12-05, §3.2 n° 4) : une plongée lancée dans les window_s s qui suivent la convergence de la Rupture et qui retombe à moins de max_distance m de son point de convergence : la faille en ligne part du point de convergence (dans l'axe de la plongée) et frappe damage_mult × plunge_line.damage (26 → 52).
- **`combos/bastion/_doc`** : Bastion relevé (audit des héros 2026-12-05, §3.2 n° 5) : l'ultime lancé en garde avec au moins min_stock de stock laisse walls murs pendant duration_s s, répartis autour du point d'impact à distance m, chacun de width m de large et thickness m d'épaisseur ; un projectile ennemi qui les touche est détruit.
- **`balance/measured/_doc`** : Mesure en jeu au banc d'essai (tools/balance/banc_mannequins.gd, 2026-12-02, niveau 1 sans objet, bot sans ultime) : DPS sur une cible au gabarit du Contremaître (boss_dps_l1, réparti entre combo et compétence ou passif : boss_melee / boss_skill) et moyenne d'un groupe serré et d'une vague étalée de 8 mannequins (wave_dps_l1). Recale le modèle des tests (balance_model.gd > calibration) et vérifie le profil de rôle (roles.json > damage_profile). À relancer après tout changement de kit.
- **`sfx/_doc`** : Sons d'attaque propres à Brèche (2026-11-25, événements de assets/data/audio.json, montés à partir de prises de son réelles par tools/audio/build_breche_sfx.py : pierre, acier lourd résonant, vide de la Faille ; aucune synthèse, GDD feedback-et-juice R-A9). swing = rempart lancé (coups 1 et 2), finisher = convergence des remparts, impact = rempart ou Bélier qui touche, thrust = Poussée des remparts (coup chargé), plunge = Chute du rempart et onde de l'attaque en dash, parry = coup encaissé en garde, dash = Bélier, ult_windup / ult_release = Citadelle de Faille. skill_throw = remparts lancés par la compétence, guard = garde posée, quake = onde de l'attaque en dash. Une clé absente rend l'ancien son. Visuel : vagues d'énergie (2026-11-25, choix de Juan David) ; sons : prises réelles.
- **`vfx/_doc`** : Effets de Brèche refaits le 2026-11-22 (src/vfx/breche_fx.gd) : la Faille et la pierre. Déchirures verticales au cœur noir et aux bords violets, pics de pierre ivoire qui jaillissent du sol, éclats qui flottent, garde en mur de blocs de lumière ; plus aucun anneau au sol. wave = ondes (convergence des remparts, Bélier, chute, Citadelle) : couronnes de pics tous les ring_spacing m, un pic tous les spike_spacing m, au plus max_spikes par onde.
- **`vfx/aaa/_doc`** : Attaques AAA de Brèche (2026-11-24, src/vfx/breche_fx.gd, GDD feedback-et-juice § Attaques AAA > Brèche). Langage NOBLE demandé par Juan David (« un vrai protecteur », référence Galio), puis « plutôt une vague d'énergie provoquée par ses remparts volants » : ses remparts libèrent des VAGUES D'ÉNERGIE en volume, dressées à mi-hauteur (shader fx_energy_wave), lumière ivoire à frange améthyste (ses gemmes). Jamais au sol, jamais entre la caméra et le héros. La Faille brute est réservée à un futur héros. style = "aaa" (défaut) ou "peint" (effets du 2026-11-22, pour comparer) ; les sons (sfx) ne dépendent pas du style. wave = vagues (max_waves vivantes au plus, moitié en qualité d'effets basse ; front dressé à height m, épaisseur radiale width m et hauteur thickness m ; éventail ±spread_deg tourné à l'opposé de la caméra quand la vague part du héros, ±spread_far_deg quand elle part plus loin (convergence : la moitié proche passe devant les ennemis) ; écho echo_ratio du rayon après echo_delay_s). arc = geste du lancer (croissant de lumière en volume du flanc vers l'avant). rempart = traîne et front de force du rempart qui vole. hit = touche (coup du combo : petite vague de wave_radius m, ±wave_half_deg, depuis la cible vers l'avant). ram = Bélier (dash). guard = bouclier d'énergie en ogive devant lui + voile discret. line = Chute du rempart (vague étroite en ligne). push = Poussée des remparts. citadel = ultime (deux arcs d'énergie qui tournent autour de lui en se resserrant, puis grande vague). Longueurs en m, durées en s, angles en degrés.
- **`look/_doc`** : Rendu du modèle (src/core/toon.gd, rendu peint façon LoL, sans contour) : brightness multiplie la texture, glow l'éclat des détails lumineux peints (texture d'émission). Direction artistique (audit AAA 2026-12-09, constat 5, design/art/planche-direction.md) : tint = teinte commune des 4 héros (lumière du monde, légèrement chaude), saturation = saturation de la texture d'albédo (1 = telle quelle), roughness_scale / metallic_scale = multiplicateurs des cartes rugosité / métal cuites, rim / rim_tint = liseré du matériau (rim_tint bas : il prend la couleur de la lumière, donc l'accent), accent = couleur du contre-jour qui n'éclaire que le héros (src/vfx/hero_accent.gd, feedback.json > hero_accent), accent_energy = son multiplicateur.
- **`entrance/_doc`** : Arrivée sur l'arène, mort, réapparition et relève (refonte squelettique 2026-11-25 : src/gameplay/player/hero_entrance.gd, hero_sequence.gd, entrance_rules.gd) : présentation seule, le corps n'est jamais mis à l'échelle. poses = poses nommées ({clip, at} image d'un clip ; {proc} pose fabriquée ; {base, ops} retouchée : hips/turn/limb/aim, repère du corps x droite y haut z devant, m et degrés). <phase>.keys = poses clés du squelette (t en s ; pose, ou clip joué de from à to ; ease linear|in|out|inout|snap ; blend en s). offset = décalage du corps (up, back en m) pendant une chute, une émergence ou une glissade seulement. walls = remparts de Brèche (spread 0 repliés à 1 déployés, drop 1 = au sol). arrival.lock_s = durée sans commandes (s, < prep_time). from + time_scale + offset_factor = reprend une autre phase en plus court. cancel_from = fraction après laquelle bouger rend la main (arrivée, réapparition, relève). wait_loading_max_s = attente max (s) de l'arrivée tant que l'écran de chargement couvre l'arène. blend_in = fondu d'entrée (s). fx = effets à l'instant at (0 à 1). color = teinte des effets.
- **`entrance/camera/_doc`** : Plans de caméra des séquences (feedback.json > sequence_camera > _doc). Arrivée : plan au ras du sol face à la Faille, poussée lente pendant qu'elle émerge, secousse et recul quand les remparts s'ouvrent, puis passage par-dessus l'épaule jusqu'à la caméra de jeu.

## Historique des réglages de `heroes/demain_9.json` (2026-12-10, audit AAA constat 25)

Les champs `_doc` / `_<clé>` de `assets/data/heroes/demain_9.json` ne gardent qu'une ligne par réglage (ce que c'est, l'unité, le sens). Le texte long d'avant, qui mêlait explication et historique des audits, est conservé ici tel quel, à raison d'une entrée par champ (chemin dans le JSON, puis l'ancien texte). Aucune valeur de réglage n'a changé.

- **`attack/_doc_audit`** : Audit des héros 2026-12-05 : la puissance passe du combo (3,1 × le Fantassin en théorie) à la boucle ancre-retour, son identité. Combo 22/25/62 → 21/23/55 ; Aller-retour 34 → 38, marque 22 → 34, recharge 3,0 → 2,6 s, plancher de recharge 1,0 → 1,4 s (boucle infinie Premier pas + Boucle temporelle).
- **`ultimate/_doc_audit`** : Audit des héros 2026-12-05 : l'ultime faisait 36 dégâts sur une cible seule (un appui + un écho, moins qu'un talon). Maintenant `strikes` appuis répartis à tour de rôle sur les cibles (toutes sur une cible seule), chacun suivi de son écho : 4 × 26 + 4 × 26 = 208 en duel, 52 par ennemi sur 4. Préparation 1,1 → 0,6 s ; `invulnerability` couvre la préparation et le trajet (0,6 + 4 × 0,14 + retour).
- **`poses/kit/_doc`** : Clips dédiés du modèle Tripo (audit AAA 2026-12-09, constat 9 ; roster_animator.gd > KIT_CLIPS, hero_flinch.gd), présentation seulement : aucun clip n'est accéléré ni ralenti pour simuler un geste, fenêtres de dégâts et timings de jeu inchangés. lead_s = délai (s) entre un effet immédiat (compétence, relâchement de charge, coup en dash, coup sauté) et l'impact du clip ; skill_hold_s / ultimate_hold_s / hit_hold_s / hit_heavy_hold_s = durées (s) pendant lesquelles ces gestes gardent la main avant que la locomotion la reprenne (tail_cancel : la fin du clip s'efface dès que le héros se déplace). heavy_knockback = recul (m/s) à partir duquel un coup reçu joue le gros coup (hit_heavy) ; un coup plus léger penche le buste à l'opposé de l'attaquant (flinch_deg degrés au plus, montée flinch_rise_s s, retour flinch_decay_s s ; de côté : side_share de l'angle en roulis). land_min_fall_speed = vitesse de chute (m/s) sous laquelle la réception n'est pas jouée ; land_lock_moving_s = durée de la réception si le héros court déjà.
- **`combos/_doc`** : Combos avancés (2026-11-14, GDD Héros & compétences > Combos avancés). Durées en ticks (60 par seconde). charge = clic maintenu : la charge commence après hold_ticks d'appui, le coup part au relâchement après au moins min_ticks de charge (sinon rien), pleine charge à full_ticks ; une paire [min, max] s'interpole selon la charge. jump_cancel = saut pendant le combo (coup en cours ou fenêtre de combo ouverte). pause_finisher = clic, clic, puis un clic entre pause_min et pause_max ticks après la fin du 2e coup. dive = Piqué (saut puis clic) : coup de pied en diagonale (speed_h vers l'avant, speed_v vers le bas) ; à la première touche elle rebondit et peut repiquer, max_bounces fois avant de toucher le sol, avec damage_per_bounce de plus par rebond réussi.
- **`combos/paradox/_doc`** : Paradoxe (audit des héros 2026-12-05, §3.2 n° 1) : un retour de l'Aller-retour qui traverse la zone d'un écho en attente (Talon à retardement ou Élan) le fait partir tout de suite à damage_ratio × les dégâts du coup d'origine (au lieu de 0,6 ou 0,7) ; ses cibles sont marquées (marque de l'Aller-retour).
- **`combos/anchored_dive/_doc`** : Ancre plongeante (audit des héros 2026-12-05, §3.2 n° 2) : un Piqué lancé pendant que l'ancre est posée la garde ouverte jusqu'à l'atterrissage (son temps est suspendu en l'air) ; le rebond n° bounce de cette chaîne rend refund_s s de recharge à l'Aller-retour.
- **`combos/reverse_elan/_doc`** : Élan inversé (audit des héros 2026-12-05, §3.2 n° 3) : l'écho d'un Élan à pleine charge déclenché pendant que l'ancre est posée part de l'ancre vers la position de Demain-9 à la fin de la ruée (au lieu de refaire le trajet de la ruée). Mêmes dégâts que l'écho normal.
- **`combos/counter_time/_doc`** : Contre-temps (audit des héros 2026-12-05, §3.2 n° 4) : un retour de l'Aller-retour qui touche un ennemi en préparation d'attaque (télégraphe) l'interrompt, quel que soit le recul (pas un Élite ni un boss, comme l'interruption normale), et rapporte ultimate.gain_interrupt à la jauge.
- **`combos/heel_refund/_doc`** : Talon suspendu (audit des héros 2026-12-05, §3.2 n° 5) : une percée (attaque en dash) qui touche une cible marquée rend dash_refund (part) de la recharge du dash, au plus une fois toutes les cooldown_s s.
- **`balance/measured/_doc`** : Mesure en jeu au banc d'essai (tools/balance/banc_mannequins.gd, 2026-12-02, niveau 1 sans objet, bot sans ultime) : DPS sur une cible au gabarit du Contremaître (boss_dps_l1, réparti entre combo et compétence ou passif : boss_melee / boss_skill) et moyenne d'un groupe serré et d'une vague étalée de 8 mannequins (wave_dps_l1). Recale le modèle des tests (balance_model.gd > calibration) et vérifie le profil de rôle (roles.json > damage_profile). À relancer après tout changement de kit.
- **`balance/measured/_doc_audit`** : 2026-12-05 : rééchelonné après l'audit des héros (banc rejoué dans le cloud avant et après : cible 120,1 → 115,8, vague 360,4 → 355,2, part de la compétence 15 → 21 %). À remesurer sur le PC.
- **`sfx/_doc`** : Sons d'attaque propres à Demain-9 (refaits le 2026-11-25 au soir, retour de Juan David : plus aucune prise « jouet » ni « cartoon », le jeu avec le temps des anciens sons revient ; tools/audio/build_demain_sfx.py, GDD feedback-et-juice R-A9) : coup de pied vif, tics d'horloge, bégaiement du temps, bande qui ralentit ou accélère, échos. swing = coup de pied qui part (coups 1 et 2), finisher = 3e coup, impact = touche, thrust = coup chargé, plunge = Piqué et attaque sautée, dash = glissade dans le temps, skill = départ de la compétence (saut dans le temps), skill_return = retour à l'ancre (le temps se replie), echo = écho du coup chargé, ult_windup / ult_release = ultime. Une clé absente rend l'ancien son.
- **`vfx/_doc`** : Effets de Demain-9 refaits le 2026-11-22 (src/vfx/demain_fx.gd) : le temps, en blanc argenté. Images rémanentes, lignes de vitesse, éclats de verre de temps suspendus puis brisés, aiguilles d'horloge sur les cibles marquées ; plus aucun anneau au sol. kick : reach (m), half_deg et tilt_deg par coup du combo, lines = lignes de vitesse, shards = éclats.
- **`vfx/aaa/_doc`** : Attaques AAA de Demain-9 (2026-11-25, revue des 4 héros, src/vfx/demain_fx.gd). style = "aaa" par défaut ; "peint" rend les effets du 2026-11-22. Lames de temps EN VOLUME (fx_meshes.crescent_volume, shader fx_energy_volume, rampe acier bleu nuit → argent → blanc) suivies de leurs échos (echo_gap_s, echo_step m en arrière, echo_fade par écho), lances fines en volume (fx_meshes.spear), traîne argentée en tube (fx_trail). Aucun anneau au sol. Tailles en m, durées en s.
- **`look/_doc`** : Rendu du modèle (src/core/toon.gd, rendu peint façon LoL, sans contour) : brightness multiplie la texture, glow l'éclat des détails lumineux peints (texture d'émission). Direction artistique (audit AAA 2026-12-09, constat 5, design/art/planche-direction.md) : tint = teinte commune des 4 héros (lumière du monde, légèrement chaude), saturation = saturation de la texture d'albédo (1 = telle quelle), roughness_scale / metallic_scale = multiplicateurs des cartes rugosité / métal cuites, rim / rim_tint = liseré du matériau (rim_tint bas : il prend la couleur de la lumière, donc l'accent), accent = couleur du contre-jour qui n'éclaire que le héros (src/vfx/hero_accent.gd, feedback.json > hero_accent), accent_energy = son multiplicateur.
- **`entrance/_doc`** : Arrivée sur l'arène, mort, réapparition et relève (refonte squelettique 2026-11-25 : src/gameplay/player/hero_entrance.gd, hero_sequence.gd, entrance_rules.gd) : présentation seule, le corps n'est jamais mis à l'échelle. poses = poses nommées ({clip, at} image d'un clip ; {proc} pose fabriquée ; {base, ops} retouchée : hips/turn/limb/aim, repère du corps x droite y haut z devant, m et degrés). <phase>.keys = poses clés du squelette (t en s ; pose, ou clip joué de from à to ; ease linear|in|out|inout|snap ; blend en s). offset = décalage du corps (up, back en m) pendant une chute, une émergence ou une glissade seulement. walls = remparts de Brèche (spread 0 repliés à 1 déployés, drop 1 = au sol). arrival.lock_s = durée sans commandes (s, < prep_time). from + time_scale + offset_factor = reprend une autre phase en plus court. cancel_from = fraction après laquelle bouger rend la main (arrivée, réapparition, relève). wait_loading_max_s = attente max (s) de l'arrivée tant que l'écran de chargement couvre l'arène. blend_in = fondu d'entrée (s). fx = effets à l'instant at (0 à 1). color = teinte des effets.
- **`entrance/camera/_doc`** : Plans de caméra des séquences (feedback.json > sequence_camera > _doc). Arrivée : travelling latéral qui suit la glissade avec un léger retard (whip-pan), claquement net au freinage, puis raccord derrière.
