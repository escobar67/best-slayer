---
status: reverse-documented
source: src/gameplay/waves/wave_manager.gd, assets/data/arena_waves.json
date: 2026-11-08
verified-by: Juan David
---

# Vagues & apparitions

> **Reverse-documented from implementation**, puis étendu : généré par `/design-system` (rétro-documentation) à partir de
> `wave_manager.gd` et `assets/data/arena_waves.json`, le 2026-11-08, complété par les décisions de l'auteur du même jour
> (composition par budget à graine, coop = plus d'ennemis, apparition en anneau, vagues spéciales environ 1 sur 4).
> Quand ce document et le code ne sont pas d'accord, ne pas supposer que le document est l'exigence.

> **Status**: Approved
> **Author**: Juan David + Claude (mode lean)
> **Last Updated**: 2026-12-02 (portes des vagues, R9b et F6b : idée retenue par Juan David le 2026-12-02 ; valeurs
> choisies par Claude, à valider en jeu)
> **Last Verified**: 2026-11-08
> **Implements Pillar**: Pilier 2 — Le hasard au service du joueur (chaque partie différente) ; Pilier 1 — lisibilité
> (on n'est jamais pris par surprise)

## Summary

Vagues & apparitions décide **quels** ennemis arrivent, **combien**, **quand** et **où**. Chaque vague reçoit un **budget
de points** qui grandit ; le jeu y « achète » des ennemis au hasard à graine, dans les limites de règles de mélange. Environ
une vague sur quatre est **spéciale** (Horde, Feu d'artifice, Garde, Chasse à l'Élite). Chaque vague sort d'**une ou
deux portes** au bord de l'arène, annoncées pendant la pause et différentes à chaque vague (R9b, 2026-12-02) ; chaque
ennemi reste annoncé par un cercle au sol. En coop, il y a simplement **plus d'ennemis**.

## Overview

Le système suit le déroulé fixé par Gestion de partie (vagues de 65 s au plus, pause de 8 s, boss à 10 et 20 min, boss final
après la vague 20). Au début de chaque vague, il tire la composition dans le flux `waves` ; pendant la vague, il fait
apparaître les ennemis par petits groupes, en respectant un plafond d'ennemis vivants, et tire leur position dans le flux
`spawns`. Il applique la montée des PV par vague et choisit les Élites et leurs affixes. Les valeurs sont dans
`assets/data/arena_waves.json`.

## Player Fantasy

« Ça monte, et je ne sais jamais tout à fait ce qui arrive. » Les premières vagues laissent respirer, puis l'arène se
remplit. Une bannière « Feu d'artifice ! » fait sourire puis paniquer. Le joueur voit toujours un cercle au sol avant qu'un
ennemi n'apparaisse : s'il se fait encercler, c'est qu'il s'est mal placé. Pendant la pause, une porte rouge s'allume au
bord de l'arène : « ils vont sortir de là ». Il choisit où les attendre, tient le passage ou se poste entre deux portes,
et les vingt vagues ne se ressemblent plus.

## Detailed Design

### Core Rules

1. **Une vague = une composition tirée au début.** Au début de la vague `w`, le système calcule son budget `B(w)` (F1), son
   type (normale ou spéciale, F4), puis achète des ennemis avec ce budget (F2). La liste est figée pour la vague.
2. **Coûts en points** : Faucheur 1, Pétard 1, Tireur 1,5, Tank 3. Un point vaut à peu près une gemme d'XP de base,
   pour rester cohérent avec XP & niveaux (F1 de ce GDD).
3. **Arrivée progressive des types** : Faucheur dès la vague 1, Tireur dès la 2, Pétard dès la 4, Tank dès la 6.
4. **Règles de mélange** (vagues normales) : au plus 35 % du budget en tireurs (Tireurs), 25 % en Tanks, 25 % en
   Pétards ; le reste en Faucheurs.
5. **Élites en plus du budget** (F3) : à partir de la vague 3. Elles arrivent dans les **40 derniers pourcents** de la
   file. Leur type (parmi les types débloqués) et leur affixe sont tirés dans `spawns`.
6. **Plafond d'ennemis vivants** `max_alive(t)` (F5) : passe de 6 à 30 entre 0 et 20 min. Les ennemis restants d'une vague
   terminée par le temps **restent** et comptent dans le plafond de la suivante.
7. **Apparition par groupes** : les ennemis arrivent par groupes de 1 à 4 du même type (taille tirée dans `spawns`), un
   groupe toutes les 0,7 s tant que le plafond le permet. Les membres d'un groupe apparaissent à moins de 3 m les uns des autres.
8. **Toujours annoncés** : chaque apparition est précédée d'un cercle au sol de 0,6 s (rouge pour le corps à corps, vert pour
   les tireurs, orange pour les Pétards, plus grand pour les Élites). Aucun ennemi n'apparaît sans cercle.
9. **Position en anneau** (F6) : entre 9 et 22 m d'un héros choisi, jamais à moins de 8 m d'**aucun** héros, sur un sol libre,
   dans l'arène, hors des zones dangereuses. *Depuis le 2026-12-02, l'anneau n'est plus que le repli des portes (R9b) ;
   il reste la règle des renforts de boss, des ennemis ramenés dans l'arène et des cartes sans porte.*
9b. **Portes des vagues** (F6b, 2026-12-02) : chaque vague arrive par **une porte** (vagues 1 à 3 en solo) ou **deux**
   (à partir de la vague 4, et toujours à plusieurs), choisies parmi les portes de la carte, au bord de l'arène (Cour :
   8 portes à 24 m du centre ; Radôme 12 : 6 portes à 25 m, dont son entrée sud). Les portes sont tirées pendant la
   préparation ou la pause qui précède la vague et **affichées aussitôt** (arche de pierre à arête cramoisie tournée
   vers le centre, voile, chevrons et lueur au sol ; hors écran, une pastille « arche + flèche » au bord de l'écran). Aucune porte de la vague
   précédente n'est reprise, et deux portes d'une même vague sont à au moins 30 m l'une de l'autre. Pendant la vague,
   les groupes sortent à tour de rôle de chaque porte ; la porte s'éteint quand toute la file est sortie. Les
   contraintes de R9 restent vraies à la sortie (8 m des héros, sol libre, hors danger) : un héros qui campe sur une
   porte fait sortir le groupe par l'autre porte, sinon par l'anneau (R9). Vague de Faille : portes violettes, au
   moins 2, et 3 à partir de la vague 12 (les portes en plus s'ouvrent au début de la vague, quand la Faille est prise ;
   2026-12-05). Jamais plus de 4 portes ouvertes à la fois, mode infini compris. Pas de
   porte avant un boss (pause qui débouche sur un boss).
10. **Fin de vague** (Gestion de partie F1) : tous les ennemis de la file sont apparus et morts, **ou** 65 s écoulées. À la
    fin, la file restante est annulée et toutes les gemmes au sol sont aimantées vers les héros (existant).
11. **Boss** : à 10:00 et 20:00, la file en cours est annulée et les apparitions s'arrêtent (les ennemis déjà présents
    restent) ; le système Boss prend la main. Après la mort du boss : pause de 8 s, puis vague suivante. Après la vague 20 :
    boss final, plus aucune vague.
12. **Montée des PV** : les PV du type sont multipliés par la courbe F1b, puis par le bonus d'Élite le cas échéant.
13. **Coop** (F7) : budget, nombre moyen d'Élites et plafond multipliés par `M(N) = 1 + 0,6 × (N − 1)`. Les PV ne changent pas.
14. **Hasard à graine** : composition et type de vague dans `waves` ; positions, tailles de groupe, Élites et affixes dans
    `spawns`. Aucun `randf()` ni `shuffle()` global. Même graine + mêmes actions → mêmes vagues.
15. **Plafond global** : jamais plus de 60 ennemis vivants (budget de performance de l'IA), quel que soit `M(N)`.

### Vagues spéciales (MVP)

| Nom (bannière) | Condition | Composition | Particularité |
|---|---|---|---|
| **Horde** | dès la vague 4 | Budget ×1,3, uniquement Faucheurs et Pétards | Plafond d'ennemis vivants ×1,5 |
| **Feu d'artifice** | Pétards débloqués | 60 % du budget en Pétards, le reste en Faucheurs | Les explosions en chaîne sont la fête |
| **Garde** | Tanks débloqués | Budget ×0,9 : 50 % Tanks, 50 % Tireurs | Les tireurs restent derrière les boucliers |
| **Chasse à l'Élite** | dès la vague 6 | Budget ×0,5 + 2 Élites en plus | Les Élites arrivent en premier |

### States and Transitions

| État | Entrée | Sortie |
|---|---|---|
| *Inactif* | partie en *Préparation* | fin de la préparation → *Composition* |
| *Composition* | début de vague | liste figée (même tick) → *Apparitions* |
| *Apparitions* | file non vide | file vide → *Nettoyage* ; 65 s → *Fin de vague* ; heure d'un boss → *Boss* |
| *Nettoyage* | tout est apparu | plus aucun ennemi de la vague → *Fin de vague* ; 65 s → *Fin de vague* |
| *Fin de vague* | gemmes aimantées | pause de 8 s → *Composition* (ou *Boss final* après la vague 20) |
| *Boss* | 10:00 / 20:00 | mort du boss → *Fin de vague* |
| *Boss final* | après la vague 20 (au plus tard 27:00) | géré par Boss et Gestion de partie |

### Interactions with Other Systems

| Système | Ce qui passe | Sens |
|---|---|---|
| Gestion de partie (6) | Horloge, durées des phases, heures des boss, liste des héros vivants et leur nombre `N` | Partie → Vagues |
| IA ennemie (10) | Type, Élite, affixe, multiplicateur de PV ; signal `died` | ↔ |
| Hasard à graine (2) | Flux `waves` et `spawns` | Hasard → Vagues |
| XP & niveaux (7) | Valeur des gemmes divisée par `M(N)` à l'apparition ; aimantation en fin de vague | Vagues → XP |
| Boss scriptés (12) | Arrêt des apparitions, reprise après la mort du boss | ↔ |
| Arène procédurale (16, VS) | Limites, sol libre, zones dangereuses | Arène → Vagues |
| Mutateurs (14), Événements (15) | Peuvent modifier budget, plafond ou forcer un type de vague (VS) | → Vagues |
| HUD (25), Feedback (24) | `wave_started(w, type)`, `wave_cleared`, bannière des vagues spéciales | Vagues → Présentation |

## Formulas

**F1 — Budget de la vague** : `B(w) = 12 + 1,3 × (w − 1)` points (avant multiplicateurs de vague spéciale et de coop).
w = 1 → 12 ; w = 8 → 21,1 ; w = 16 → 31,5 ; w = 20 → 36,7.
*Cohérence avec XP & niveaux* : pour une vague de ~65 s vers la minute `t`, cela donne environ `K(t) = 13 + 0,9·t` morts
par minute. À vérifier par simulation (écart toléré : ±15 % sur `X(t)`).

**F1b — Montée de fin de partie** *(décision 2026-11-12, retour de jeu : une fois le héros fort, les vagues tardives
devenaient trop faciles, les boss restaient bien réglés)* : au-delà de la vague `late_from_wave` = 6, budget et PV gagnent
un terme quadratique. `d = max(w − 6, 0)` ; `B(w) = 12 + 1,3 × (w − 1) + 0,05 × d²` ; PV (R12) :
`1 + 0,58 × (w − 1) + 0,017 × d²`. Le budget vaut 21,3 en vague 8 et 46,5 en vague 20. Le coefficient de PV de fin de partie est passé de 0,02 à 0,017 en v87, soit environ 4 % de PV de moins à la vague 20. Voir le [bilan v87](../../production/audits/2026-11-30-equilibrage.md).

**F8 — Dégâts des ennemis par vague** : un ennemi apparu à la vague `w` frappe avec
`(1 + 0,04 × (w − 1)) × multiplicateur de difficulté` (vague 20 : ×1,76 en Normal) ; projectiles et flaques d'Élites
compris, explosions entre ennemis et boss exclus.

**F2 — Achat des ennemis** : tant qu'il reste du budget, on tire un type parmi ceux débloqués et autorisés (flux `waves`,
poids : Faucheur 4, Tireur 2, Pétard 2, Tank 1) ; si son coût dépasse le budget restant ou sa part maximale
(règle 4), on le retire du tirage. Quand plus rien n'est achetable, le reste (< 1 point) est perdu. La file est ensuite
mélangée (`shuffle` du flux `waves`), puis les Élites sont insérées (règle 5).

**F3 — Nombre d'Élites** : pour `w ≥ 3`, `e(w) = (0,45 + 0,03 × (w − 1)) × M(N)` ; on en place `⌊e⌋`, plus une avec la
probabilité `e − ⌊e⌋` (flux `spawns`). Pour `w < 3`, 0. *Exemple* : solo, w = 10 → e = 0,72 → 1 Élite dans 72 % des cas.

**F4 — Type de vague** : à partir de la vague 4, chaque vague qui ne suit pas directement un boss est spéciale avec une
probabilité de 25 % (flux `waves`) ; jamais deux spéciales d'affilée ; une spéciale est **garantie** après 5 vagues
normales de suite. Le type est tiré uniformément parmi les spéciales dont la condition est remplie.

**F5 — Plafond d'ennemis vivants** : `max_alive(t) = min(round((6 + 24 × min(t / 20, 1)) × M(N)), 60)`, `t` en minutes.
t = 0 → 6 ; t = 10 → 18 ; t ≥ 20 → 30 (solo). Horde : × 1,5, toujours plafonné à 60.

**F6 — Position d'apparition** : pour chaque groupe, on choisit un héros vivant (à tour de rôle, en commençant par un
emplacement tiré dans `spawns`), puis jusqu'à 25 essais : angle uniforme, rayon uniforme dans [9 ; 22] m autour de ce héros.
Un essai est valide s'il est à ≥ 8 m de tout héros, sur un sol libre, dans l'arène et à ≥ 4 m de toute zone dangereuse.
Sans essai valide : l'essai le plus éloigné de tous les héros.

**F6b — Porte et point de sortie** (2026-12-02) : nombre de portes `g(w, N) = 1` si `w < 4` et `N = 1`, sinon 2
(`gates.count`, `count_late`, `late_from_wave`, `coop_count`). Tirage dans `spawns`, une fois par vague, pendant la pause :
candidates = portes sur sol libre, privées de celles de la vague précédente (toutes si moins de `g` restent) ; première
porte uniforme ; seconde uniforme parmi les candidates à ≥ `min_separation` = 30 m de la première (toutes les restantes à
défaut). Point de sortie d'un groupe : jusqu'à `attempts` = 10 essais, angle uniforme, rayon uniforme dans
[0 ; `spread` = 3] m autour de la porte, valide selon R9 ; sinon l'autre porte ; sinon F6. Les membres du groupe suivent
R7 autour de ce point (donc à ≤ 3 + 1,4 m de la porte).
Vague de Faille (2026-12-05) : `g_F(w, N) = max(g(w, N), 2)` si `w < 12`, sinon `max(g(w, N), 3)` (`rift_count`,
`rift_count_late`, `rift_late_from_wave`) ; les portes en plus sont tirées au début de la vague avec les mêmes règles.
Toujours `min(g, max_count = 4)`.
*Exemple* (Cour, vague 4 solo) : portes 0 (0 ; −24) et 2 (24 ; 0), distantes de 33,9 m ; la porte 1 (17 ; −17), à
18,4 m de la porte 0, n'aurait pas pu l'accompagner. Vague 5 : ni 0 ni 2.

**F7 — Coop** : `M(N) = 1 + 0,6 × (N − 1)` → N = 2 : ×1,6 ; N = 3 : ×2,2 ; N = 4 : ×2,8. S'applique au budget (F1),
aux Élites (F3) et au plafond (F5). Les gemmes sont divisées par `M(N)` (XP & niveaux), donc l'XP totale par joueur ne
gonfle pas.

## Edge Cases

- **Aucun héros vivant** pendant une vague : les apparitions sont suspendues (pas de file qui se vide dans le vide) ;
  l'horloge de la vague continue.
- **Vague terminée par le temps avec beaucoup d'ennemis restants** : ils restent ; la vague suivante n'ajoute des ennemis
  que dans la limite du plafond. Pas d'accumulation au-delà de 60.
- **Heure du boss pendant une vague spéciale** : la vague est annulée comme une autre (règle 11).
- **Budget trop faible pour le type spécial tiré** (ex. Chasse à l'Élite en début de partie) : impossible, les conditions
  de F4 l'excluent.
- **Ennemi apparu dans un mur** (arène procédurale) : la validation de sol libre l'évite ; en dernier recours, il est
  téléporté au point valide le plus proche.
- **Héros sur une porte** (R9b) : aucun point de cette porte n'est à 8 m de lui ; le groupe sort par l'autre porte,
  sinon par l'anneau F6. Tenir une porte la « ferme » donc, mais pas la vague.
- **Héros solo mort pendant la pause** : les portes sont tirées et annoncées quand même (R9 est vérifié à la sortie).
- **Boss à l'heure pendant une pause où des portes sont annoncées** : les portes s'éteignent avec la file ; elles sont
  tirées de nouveau dans la pause qui suit le boss.
- **Partie suspendue pendant une pause** : les portes déjà annoncées sont sauvegardées (`gates_next`) et réaffichées à la
  reprise sans nouveau tirage ; la mémoire de la vague précédente aussi (`gates_prev`).
- **Coop en réseau** : l'hôte tire les portes ; les invités les reçoivent dans l'état de la partie (bits de l'état de
  pause, `EventBatch.STATUS_GATES_SHIFT`) et les affichent seulement.
- **Mutateur qui change les coûts** (VS) : les règles de mélange s'appliquent après le changement.
- **Écarts avec le code actuel** : composition écrite à la main (5 vagues) au lieu du budget ; victoire à la vague 5 ;
  fin de vague au nettoyage seulement ; `max_alive` fixe à 6 ; pause de 3 s et préparation de 2 s ; `shuffle()` et
  `randf()` globaux ; un seul joueur ; Élites sans affixe ; apparitions une par une ; pas de vagues spéciales ni d'arrêt
  pour les boss. La victoire à la vague 5 reste acceptable pour la tranche verticale.

## Dependencies

**Amont (GDD écrits)** : Gestion de partie (6), IA ennemie (10), Hasard à graine (2), XP & niveaux (7), Données (1).
**Aval** : Boss scriptés (12), Mutateurs (14), Événements (15), Arène procédurale (16), HUD (25), Feedback (24) — provisoires.

**Interface proposée (provisoire, à figer par ADR)** : `WaveDirector` (`start_wave(w)`, `compose(w) -> WavePlan`,
`stop_for_boss()`, `resume()`) ; `WavePlan` (type, file d'entrées `{type, elite, affix}`, budget) ;
`SpawnPlacer.pick(hero, constraints) -> Vector3` ; signaux `wave_started(w, kind)`, `wave_cleared(w)`, `enemy_spawned(enemy)`.

## Tuning Knobs

Dans `assets/data/arena_waves.json` (nouveau schéma) :

| Réglage | Valeur | Plage sûre | Effet |
|---|---|---|---|
| `budget_base`, `budget_growth` | 12 / 1,3 | 8 – 16 / 0,8 – 2 | Densité et montée |
| Coûts des types | 1 / 1,5 / 1 / 3 | — | Mélange et XP |
| Poids des types | 4 / 2 / 2 / 1 | — | Variété |
| Parts max (tireurs / Tanks / Pétards) | 35 / 25 / 25 % | — | Lisibilité |
| Vague de déblocage des types | 1 / 2 / 4 / 6 | — | Apprentissage progressif |
| Élites `e(w)` | 0,45 + 0,03 w | — | Pics de menace |
| `max_alive` | 6 → 30 en 20 min | 20 – 40 en fin | Chaos maximal |
| `health_growth_per_wave` | 0,58 | Courbe F1b | Croissance linéaire des PV |
| `health_growth_late` | 0,017 | Courbe F1b | Croissance supplémentaire après la vague 6 |
| Chance de vague spéciale / garantie | 25 % / après 5 | 15 – 35 % | Surprise |
| `M(N)` par joueur en plus | 0,6 | 0,4 – 0,8 | Difficulté en coop |
| Anneau d'apparition | 9 – 22 m, ≥ 8 m | — | Encerclement (repli des portes) |
| Portes : nombre (`gates.count` / `count_late` / `late_from_wave` / `coop_count`) | 1 / 2 / vague 4 / 2 | `late_from_wave` 3 – 8 | Une seule entrée à tenir au début, deux fronts ensuite |
| Portes de Faille (`rift_count` / `rift_count_late` / `rift_late_from_wave`) | 2 / 3 / vague 12 | 3 – 4 | Une vague de Faille se lit plus dure : un front de plus |
| Portes ouvertes au plus (`max_count`) | 4 | 3 – 4 | Au-delà, plus de front lisible (mode infini compris) |
| Portes : `min_separation` | 30 m | 20 – 40 | Deux portes d'une vague jamais côte à côte |
| Portes : `spread` | 3 m | 2 – 5 | Au-delà, on ne lit plus d'où ils sortent |
| Portes de la carte (`gate_points`) | Cour 8, Radôme 6 | ≥ 2 × `count_late` + 1 | Variété d'une vague à l'autre |
| Taille des groupes / intervalle | 1 – 4 / 0,7 s | — | Rythme |

## Visual/Audio Requirements

- Cercle d'apparition coloré par famille, qui grandit en 0,6 s (existe ; couleurs à étendre).
- Portes bâties (R9b, 2026-12-03) : chaque point de porte de la carte porte un **portail de pierre permanent** tourné
  vers le centre (piliers solides avec socle et imposte, tête en plein cintre à écoinçons pleins, clé, corniche, fond
  sombre dans l'ouverture ; `arena_waves.json > gate_portals`, remplacé par carte). Éteint, c'est du décor désaturé ;
  annoncée, la porte rouge s'allume exactement dans son ouverture (sans encadrement fantôme, `look.stone_hidden`) et
  les ennemis sortent de l'ombre. Les piliers sont des obstacles (couche 1) : on ne les traverse pas et aucune
  apparition n'y tombe. Vérifié par `tests/unit/waves/wave_gate_portal_test.gd` et CA-16 (intégration).
- Porte de vague (R9b) : arche de 5,2 × 7 m tournée vers le centre, encadrement de pierre sombre et arête intérieure
  cramoisie (`#C81E2E` : le rouge des apparitions tiré vers le carmin, car `#E0331F` virait à l'orange en plein jour ;
  violette en vague de Faille), voile rouge qui la remplit, lueur douce au sol devant elle, trois chevrons au sol qui
  défilent vers l'arène ; vive pendant la pause, plus
  discrète pendant la vague, fondu à la fermeture (`arena_waves.json > gates > look`). Forme d'une porte, jamais une
  colonne (balises des événements) ni un disque (télégraphes).
- Son des portes (2026-12-02), joué à la position de chaque porte, une fois par temps : **annonce** `gate_announce`
  (P1 : jamais coupé, audible hors champ, il dit d'où vient la vague — deux coups de tambour de guerre, pierre qui frotte,
  sol qui gronde ; ni cloche ni cuivre, réservés à `wave_start`) ; **ouverture** `gate_open` au début de la vague (P2 —
  herse de métal qui grince et claque, coup sourd, air qui s'engouffre), sous la cloche de `wave_start`. Événements
  nommés par `gates.look.sound_announce` / `sound_open` (vide = muet), niveaux dans `audio.json`, montage
  `tools/audio/build_gate_sfx.py` (prises réelles CC0). Même son en vague de Faille. Chez l'invité, mêmes sons par
  `mirror_gates`.
- Bannière de vague : « Vague 7 » ; vague spéciale : nom + couleur propre + son distinctif, 2 s avant la première apparition.
- Fin de vague : son de soulagement et gemmes qui volent vers les héros (existe).

## Game Feel

Alternance tension / respiration : la pause de 8 s doit faire du bien. Les vagues spéciales cassent la routine sans être
injustes : chacune a un contre évident (Horde → finisher et zone ; Feu d'artifice → reculer et renvoyer les Pétards ;
Garde → contourner ; Chasse → se concentrer sur une cible).

## UI Requirements

- HUD : numéro de vague, type de vague spéciale, temps restant de la vague, nombre d'ennemis restants.
- Pas de compte des vagues totales affiché au MVP en dehors de la tranche verticale (« Vague 7 / 20 » à confirmer).

## Cross-References

`design/gdd/gestion-de-partie.md` (F1 déroulé, F6 point sûr), `design/gdd/ia-ennemie.md` (types, Élites, affixes,
plafond de 60), `design/gdd/xp-et-niveaux.md` (F1 revenu, division par `M(N)`), `design/gdd/hasard-a-graine.md` (flux).

## Acceptance Criteria

*Rédigés en mode lean. Tests dans `tests/unit/waves/` et `tests/integration/waves/`.*

| # | Couvre | Critère (**Étant donné** / **Quand** / **Alors**) | Type de test |
|---|---|---|---|
| CA-01 | F1 | **Étant donné** w = 1, 8, 20 en solo, **quand** on calcule le budget, **alors** 12 ; 21,1 ; 36,7. | Logique — `test_budget.gd` |
| CA-02 | F2, R4 | **Étant donné** 1 000 compositions de la vague 10 (graines différentes), **quand** on les analyse, **alors** coût total ≤ budget et > budget − 1, aucune part ne dépasse sa limite, et chaque type débloqué apparaît au moins une fois sur l'ensemble. | Logique — `test_composition.gd` |
| CA-03 | R3 | **Étant donné** les vagues 1, 3 et 5, **quand** on compose, **alors** aucun Tank avant la vague 6, aucun Pétard avant la 4, aucun Tireur à la vague 1. | Logique — `test_unlocks.gd` |
| CA-04 | F3, R5 | **Étant donné** 10 000 vagues 10 en solo, **quand** on compte les Élites, **alors** moyenne 0,72 ± 0,02, aucune aux vagues 1 et 2, et chaque Élite se trouve dans les 40 derniers pourcents de la file (sauf Chasse à l'Élite). | Logique — `test_elites.gd` |
| CA-05 | F4 | **Étant donné** 10 000 parties simulées, **quand** on regarde la suite des types, **alors** jamais deux spéciales d'affilée, jamais 6 normales d'affilée à partir de la vague 4, jamais de spéciale avant la vague 4 ni juste après un boss. | Logique — `test_special_waves.gd` |
| CA-06 | F5, R15 | **Étant donné** t = 0, 10, 20 min en solo puis N = 4 à 20 min, **quand** on calcule le plafond, **alors** 6, 18, 30 puis 60 (plafond global) ; le nombre d'ennemis vivants ne le dépasse jamais. | Logique — `test_max_alive.gd` |
| CA-07 | F6, R9 | **Étant donné** 2 héros à 10 m l'un de l'autre, **quand** 500 positions sont tirées, **alors** toutes sont à ≥ 8 m des deux héros, entre 9 et 22 m du héros choisi, sur un sol libre et dans l'arène. | Intégration — `test_spawn_ring.gd` |
| CA-08 | R8 | **Étant donné** une vague complète, **quand** on compte les apparitions, **alors** chaque ennemi a été précédé d'un cercle de 36 ticks à sa position. | Intégration — `test_spawn_marker.gd` |
| CA-09 | R10, R6 | **Étant donné** une vague dont 5 ennemis restent vivants à 65 s, **quand** la vague suivante commence, **alors** la file restante est annulée, les 5 restent, et les nouvelles apparitions respectent le plafond en les comptant. | Intégration — `test_wave_timeout.gd` |
| CA-10 | R11 | **Étant donné** l'horloge qui atteint 10:00 en pleine vague, **quand** le boss arrive, **alors** plus aucune apparition jusqu'à sa mort, puis 8 s de pause et la vague suivante. | Intégration — `test_boss_pause.gd` |
| CA-11 | R12 | En vague 11, un Faucheur en Normal solo a 216,75 PV selon F1b. En Élite, il a 1 083,75 PV avant affixe. | Logique — `tests/unit/waves/wave_composer_elites_test.gd` |
| CA-12 | F7 | **Étant donné** N = 3 à la vague 1, **quand** on compose, **alors** budget 26,4 et plafond 13 (round(6 × 2,2)) ; la valeur d'une gemme de Faucheur vaut 1/2,2. | Logique — `test_coop_scaling.gd` |
| CA-13 | R14 | **Étant donné** la même graine, **quand** on joue 10 vagues deux fois avec les mêmes entrées, **alors** compositions, types de vague, Élites, affixes et positions sont identiques ; le lint ne trouve aucun `randf()`/`shuffle()` global dans `src/gameplay/waves/`. | Intégration — `test_wave_determinism.gd` |
| CA-15 | R9b, F6b | **Étant donné** 200 vagues de suite sur chaque carte, **quand** on tire les portes, **alors** aucune porte de la vague précédente n'est reprise, deux portes d'une même vague sont à ≥ 30 m, une porte sur sol bloqué n'est jamais tirée, et la même graine donne les mêmes portes. | Logique — `tests/unit/waves/wave_gates_test.gd` |
| CA-16 | R9b | **Étant donné** la Cour au début d'une partie, **quand** la préparation commence, **alors** une porte est annoncée ; chaque apparition de la vague 1 est à ≤ `spread` + `group_radius` de cette porte ; la pause suivante annonce d'autres portes ; les portes s'éteignent quand la file est vide. | Intégration — `tests/integration/waves/wave_gates_flow_test.gd` |
| CA-14 | F1 ↔ XP | **Étant donné** une simulation d'un joueur qui nettoie chaque vague à 80 % de sa durée, **quand** on mesure l'XP cumulée à 3, 10 et 25 min, **alors** elle reste à ±15 % de `X(t)` (XP & niveaux F1). | Intégration — simulation d'équilibrage |

**Classement** : 8 **Logique** et 6 **Intégration**, tous bloquants pour le MVP (CA-12 en attente jusqu'à l'Alpha).
Bannières et couleurs : captures et test de jeu.

## Open Questions

1. Afficher « Vague 7 / 20 » ou seulement « Vague 7 » (garder une part de surprise) ?
2. Les vagues spéciales doivent-elles donner une petite récompense (gemmes bonus, relance) ?
3. Croissance des PV linéaire (+12 % par vague, ×3,3 à la vague 20) : à valider face à la puissance réelle des builds au test de jeu.
4. PVP : les vagues de « sbires » des Objectifs PVP (23) réutiliseront-elles ce système ?

## Historique des réglages de `arena_waves.json` (2026-12-10, audit AAA constat 25)

Les champs `_doc` / `_<clé>` de `assets/data/arena_waves.json` ne gardent qu'une ligne par réglage (ce que c'est, l'unité, le sens). Le texte long d'avant, qui mêlait explication et historique des audits, est conservé ici tel quel, à raison d'une entrée par champ (chemin dans le JSON, puis l'ancien texte). Aucune valeur de réglage n'a changé.

- **`_doc_break_time`** : Pause entre deux vagues en solo (s). 8 depuis l'avis extérieur du 2026-12-05 (6 s était court en solo pour souffler et lire les portes annoncées). Plage sûre : 6 à 10. La coop a sa propre pause (coop_break).
- **`coop_break/_doc`** : Pause entre les vagues à plusieurs (retour du premier test entre amis, 2026-11-22 : 6 s trop court pour les offres et la forge, rien ne se met en pause en coop). Au moins base s ; ensuite, tant qu'un joueur vivant a sa forge, l'étal du Marchand ou son offre ouvert (MatchServer.break_busy_slots), la pause l'attend, jusqu'à hold_max s depuis son début. Une Faille ouverte l'allonge à rift.decision_time comme en solo. Le temps passé au-delà de break_time (pause du solo) est retiré de l'horloge de rythme (MatchServer.pace_clock) : boss à l'heure, enrage, limite de temps, ennemis vivants et valeur de l'XP suivent le rythme du solo. Solo : break_time seul (la forge et l'offre y mettent le jeu en pause). Plages sûres : base 8 à 20, hold_max 20 à 60 (au-delà, un joueur absent bloque l'équipe trop longtemps).
- **`rift/_doc`** : La Faille (GDD Événements aléatoires, section La Faille) : au début d'une pause, à partir de from_wave, chance (flux rift), garantie après pity pauses sans Faille ; jamais avant un boss ni deux pauses de suite ; au plus max_per_match. Pause allongée à decision_time s quand une Faille est ouverte. Vague de Faille : budget ×budget_mult, PV ×health_mult, dégâts ×damage_mult, Élites +elite_bonus. Récompense par héros vivant : reward (monnaies) + offre au moins reward_min_rarity.
- **`_doc_late`** : Montée de fin de partie (F1b, F8) : à partir de la vague late_from_wave, budget et PV gagnent un terme quadratique (budget_growth_late × d², health_growth_late × d², d = w − late_from_wave) ; les dégâts des ennemis (hors boss) croissent de damage_growth_per_wave par vague.
- **`_doc_coop`** : Coop (GDD Multijoueur PVE V1, V4, V5, F1 à F4 ; décision Q2 A du 2026-11-22) : nombre d'ennemis × M(N) = 1 + coop_scale_per_player × (N − 1) ; PV des ennemis (Élites comprises, boss exclus) × H(N) = 1 + coop_health_per_player × (N − 1) ; un Élite reçoit un second affixe avec la probabilité coop_second_affix_per_player × (N − 2) (25 % à 3 joueurs, 50 % à 4). N = héros au début de la vague.
- **`_doc_boss_add_min_distance`** : Renforts des boss (Contremaître, Grand Recycleur, œufs de la Mère Crachat) : au moins boss_add_min_distance m de tout héros, point écarté sans hasard (SpawnPlacer.keep_away). Avis extérieur du 2026-12-05 : avant, aucune distance minimale, un renfort pouvait apparaître collé au héros. 0 = comme avant. Plage sûre : 3 à 6 (au-delà, le renfort ne menace plus).
- **`_doc_ground`** : Sol d'apparition (chantier arène 2026-11-14) : un rayon descend de spawn_free_probe_height au-dessus du point ; il doit toucher le sol à spawn_ground_tolerance près de y = 0, sur un sol plat (normale verticale ≥ spawn_ground_min_normal_y) : pas d'apparition dans un bassin ni sur la pente d'une estrade.
- **`_doc_escape`** : Filet de sécurité (2026-11-27) : un ennemi à plus de escape_margin m hors de l'arène (derrière le muret) pendant escape_delay s est ramené sur la piste à un point d'apparition valable (wave_manager.gd > _recover_escaped), sinon la vague ne finit jamais. Cour : 27 + 4 = 31 m, le mur ; le Radôme a sa marge dans arena_maps.json.
- **`_doc_spawn_sound`** : Son d'apparition d'un groupe (avis extérieur du 2026-12-05, priorité 1 : une apparition hors du champ de la caméra doit s'entendre). event (audio.json) joué une fois par groupe à sa position, spatialisé, quand ses anneaux d'arrivée s'allument ; aussi pour les renforts de boss. Un groupe qui sort à moins de merge_radius m du précédent moins de min_gap s après lui ne rejoue pas le son (une porte qui enchaîne les groupes ne fait pas de rafale). enabled false = muet comme avant. Plages sûres : min_gap 0,3 à 1,5 (group_interval vaut 0,7), merge_radius 3 à 10.
- **`_doc_gates`** : Portes des vagues (GDD Vagues & apparitions R9b, F6b ; idée retenue le 2026-12-02) : chaque vague arrive par count porte(s) (count_late à partir de la vague late_from_wave, au moins coop_count à plusieurs), tirées dans le flux spawns parmi gate_points ([x, z] au sol, au bord de l'arène, remplacés par carte dans arena_maps.json) pendant la pause qui la précède, et affichées tout de suite (arche tournée vers le centre, chevrons au sol, flèches du HUD). Aucune porte de la vague précédente n'est reprise s'il en reste assez ; deux portes d'une même vague sont à au moins min_separation m l'une de l'autre. Chaque groupe sort à tour de rôle d'une porte, dans un cercle de spread m (attempts essais, mêmes contraintes R9 : à au moins spawn_min_distance m de tout héros) ; si un héros campe sur la porte, l'autre porte, sinon l'anneau F6. Les renforts des boss et les ennemis ramenés dans l'arène gardent l'anneau. enabled false = anneau seul (avant le 2026-12-02). color : cramoisi #c81e2e (rouge des apparitions tiré vers le carmin : en plein jour, #e0331f virait à l'orange du feu, relecture DA du 2026-12-02). look : largeur et hauteur de l'arche (m), épaisseur de l'arête rouge (frame) et de l'encadrement de pierre (stone, couleur stone_color), profondeur de la lueur au sol (ground_reach), chevrons (nombre, taille, écart), énergie pendant l'annonce et pendant la vague, durée du fondu (s), lueur au pied de la porte (énergie, portée en m). look.scale : échelle de la porte allumée ET de son portail de pierre (mesures ci-dessus avant échelle ; 0,7 depuis l'avis extérieur du 2026-12-05 : portails moins massifs, arche rouge gardée), spread est donné après échelle. Vague de Faille (avis extérieur du 2026-12-05, retenu par Juan David) : au moins rift_count portes (2), puis rift_count_late (3) à partir de la vague rift_late_from_wave (12) ; les portes en plus s'ouvrent au début de la vague, quand la Faille est prise (WaveGates.pick_more), en violet. max_count : plafond de portes ouvertes à la fois, toutes règles comprises (4 : le plafond du mode infini ; au-delà, les portes ne se lisent plus et l'arène devient un anneau d'apparition ; la durée d'une partie très longue se règle par la difficulté, pas par le nombre de portes). Plages sûres : scale 0,6 à 1,0 : spread 2 à 5 (au-delà, la porte ne se lit plus), min_separation 20 à 40, late_from_wave 3 à 8.
- **`_doc_gate_portals`** : Portails bâtis des portes (GDD Vagues & apparitions R9b ; 2026-12-03, « de vraies ouvertures dans le décor ») : un portail de pierre permanent à chaque point de gate_points, tourné vers le centre (src/levels/wave_gate_portal.gd). Ouverture calée sur gates.look (width + frame) : l'arête rouge de la porte allumée se pose juste dedans et son encadrement de pierre fantôme disparaît (look.stone_hidden). Piliers solides en couche 1 (collide) : le héros ne les traverse pas et aucune apparition n'y tombe. Mesures en m : pillar_width, depth (épaisseur du mur), head_extra (pierre au-dessus de l'arc), socle (plinth_height, plinth_margin), imposte (impost_height, impost_margin), clé (keystone_width, keystone_height, keystone_out), corniche (cornice_height, cornice_margin), arch_steps (segments de l'arc). tint : teinte de la pierre triplanaire du décor (désaturée, bible §4) ; void_color : fond de l'ouverture, d'où sortent les ennemis ; void_inset : retrait du fond (part de depth). enabled false = arche seule, comme avant le 2026-12-03. Remplacé par carte (arena_maps.json > arena_overrides > gate_portals).
- **`_doc_gate_slabs`** : Dalles gravées des points de porte (avis extérieur du 2026-12-05, retenu par Juan David) : les portes sont des déchirures qui s'ouvrent (gates.look.style = tear) et les portails de pierre permanents sont retirés (gate_portals.enabled false) ; chaque emplacement garde un repère au sol : dalle sombre de width × depth m, height m de relief (bornée sous 0,1 m : pas de collision), rainure et encoches de bronze terni (inlay_color) dans l'axe de la déchirure (src/levels/wave_gate_slab.gd). tint : teinte de la pierre triplanaire (désaturée, bible §4). enabled false = pas de dalle. Remplacé par carte (arena_maps.json > arena_overrides > gate_slabs).
- **`_doc_gate_points`** : Portes de la Cour des Astres Morts : milieux des quatre côtés, à 24 m du centre (sol plat, en deçà des terrasses est et ouest qui commencent à 26,2 m ; 34 m entre deux portes voisines). Quatre portes au lieu de huit depuis l'avis extérieur du 2026-12-05 (une ou deux servent par vague, huit arches chargeaient le tour de l'arène).
- **`coop_respawn/_doc`** : Coop (GDD Gestion de partie F3, GDD Multijoueur PVE M1, M7) : délai par héros min(base + per_minute × t ; max) s, t en minutes de partie, sans limite de vies. difficulty_mult multiplie le délai (M7 : Difficile × 1,5) ; auto_respawn faux = aucune réapparition automatique, le héros ne revient que relevé par un allié (M7 : Cauchemar). Le solo garde solo_respawns / respawn_delay.
- **`pvp_respawn/_doc`** : PVP (GDD Gestion de partie F4) : délai de réapparition min(base + per_level × L + per_minute × t ; max) s, L = niveau du héros, t en minutes de partie (plan multijoueur E07 : valeurs sorties du code).
- **`revive/_doc`** : Réanimation par un allié en coop (GDD Multijoueur PVE M3 à M5, F10) : un allié vivant reste à moins de radius m (au sol) de la stèle pendant min(time + time_growth × r ; time_max) s, r = réanimations déjà reçues par ce héros. Chaque coup reçu par le sauveteur (hors dégâts sur la durée) ajoute hit_pause s de pause ; sortir du rayon remet à zéro ; un seul sauveteur compte. Retour sur la stèle avec health × PV max et invuln s d'invulnérabilité. Pas de progression pendant phase_lock s après un changement de phase de boss (M5). marker_colors : couleur de joueur J1 à J4, blanc cassé, vert menthe désaturé, gris-bleu, corail clair (hors couleurs réservées et loin du violet de la Faille ; remplace la proposition L5 du GDD, relecture G1 du 2026-11-21).
- **`player_outline/_doc`** : Coop (GDD Multijoueur PVE L5, CA-14) : contour de chaque héros à la couleur de son joueur (revive.marker_colors), par tampon de stencil sur les matériaux de son modèle (src/core/player_outline.gd), posé par le HUD des alliés ; rien en solo. thickness : épaisseur en mètres (0 = aucun contour ; 0,02 à 0,04 se lit depuis la caméra de jeu sans empâter la silhouette).
- **`difficulties/_doc`** : Choisie au lancement (menu principal). Multiplie le budget des vagues (nombre d'ennemis), le plafond d'ennemis vivants (borné par max_alive_cap), les PV et les dégâts des ennemis hors boss ; respawns = réapparitions en solo (0 = une seule vie). Les boss ne changent pas.
