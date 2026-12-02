# Partie de 20 vagues mesurée — 2026-12-02

Mission `s-equilibrage-20` (page Suivi) : équilibrer la partie complète par des mesures (durée, morts, puissance).
Données du jeu : `data_version` du `main` du 2026-12-02 (après #171), aucune valeur modifiée par ce lot.

## Ce qui a été mesuré

**20 parties complètes** de l'Arène (Cour des Astres Morts, mode « Partie complète », 20 vagues et 3 boss), jouées sans
écran par un bot, environ 6 fois plus vite que le temps réel (`tools/balance/partie_mesuree.gd`, voir
`tools/balance/README.md`). Le tableau final porte sur les **12 parties du bot « moyen » réglé** (4 héros × graines 1, 2,
3) ; les autres ont servi à corriger le bot (recul permanent, blocage contre un mur, héros à distance trop près, fin de
combat de boss mal détectée) ou à comparer le profil « habile », qui esquive chaque télégraphe et n'a pas fait mieux.

Le bot n'est pas un joueur. Il frappe en continu, lance compétence et ultime dès que possible, recule brièvement après
un gros coup, mais **ne lit aucun télégraphe, n'utilise ni la forge ni les autels** et prend la carte la plus rare de
chaque offre. Comme le même bot joue les quatre héros, **les écarts entre héros sont la mesure la plus fiable** ; les
valeurs absolues (morts surtout) ne valent pas pour un humain.

Reproduire :

```
tools/balance/lancer_parties.sh <godot 4.7.2> /tmp/mesures \
  fantassin:1:moyen breche:1:moyen demain_9:1:moyen severe:1:moyen   # 2 parties à la fois, ≈ 8 min chacune
python3 tools/balance/rapport_parties.py /tmp/mesures
<godot> --headless --path . -s res://tools/balance/dps_modele.gd       # DPS prévu par le modèle des tests
```

## Résultats

### Durée totale et boss

| Héros | Fin de partie (3 graines) | Durée | Défaite réelle (3e mort du bot) |
|---|---|---|---|
| Fantassin | 3 victoires | 27:33 à 27:40 | vagues 2 à 4 |
| Brèche | 1 victoire, 2 parties au plafond de 40:00 | 28:02 / 40:00 / 40:00 | vagues 4 à 6 |
| Demain-9 | 2 victoires, 1 plafond | 31:56 / 32:43 / 40:00 | vague 3 |
| Sévère | 1 victoire, 2 plafonds | 39:37 / 40:00 / 40:00 | vagues 3 et 4 |

Cible du GDD Gestion de partie F7 : 25 à 30 min. **Le Fantassin y est (27:35), les trois autres non** : leurs combats de
boss durent deux à cinq fois plus longtemps.

| Héros | Créneau | Boss tirés | Arrivée (médiane) | Niveau | Durée (médiane) | DPS au contact | Part au contact | Morts pendant le combat |
|---|---|---|---|---|---|---|---|---|
| fantassin | 1er boss (11 500 PV) | Contremaître, Mère-Crachat | 8:04 | 11 | 65 s | 244 (n=2) | 0,74 (n=2) | 1 |
| breche | 1er boss (11 500 PV) | Contremaître, Mère-Crachat | 7:41 | 10 | 167 s | 102 | 0,80 | 3 |
| demain_9 | 1er boss (11 500 PV) | Contremaître, Mère-Crachat | 7:24 | 10 | 142 s | 83 | 0,90 | 1 |
| severe | 1er boss (11 500 PV) | Contremaître, Mère-Crachat | 8:14 | 10 | 264 s | 80 | 0,37 | 16 |
| fantassin | 2e boss (30 500 PV) | Contremaître, Mère-Crachat | 18:30 | 18 | 112 s | 499 (n=2) | 0,72 (n=2) | 3 |
| breche | 2e boss (30 500 PV) | Contremaître, Mère-Crachat | 20:00 | 18 | 291 s | 195 | 0,54 | 14 |
| demain_9 | 2e boss (30 500 PV) | Contremaître, Mère-Crachat | 19:32 | 18 | 312 s (1 coupé à 40:00) | 197 | 0,46 | 10 |
| severe | 2e boss (30 500 PV) | Contremaître, Mère-Crachat | 20:00 | 16 | 380 s | 135 | 0,52 | 20 |
| fantassin | boss final (94 000 PV) | Grand Recycleur | 25:15 | 24 | 137 s | 713 (n=2) | 0,95 (n=2) | 1 |
| breche | boss final (94 000 PV) | Grand Recycleur | 27:00 | 21 | 623 s (1 coupé à 40:00) | 316 | 0,36 | 10 |
| demain_9 | boss final (94 000 PV) | Grand Recycleur | 27:00 | 21 | 343 s | 285 | 0,95 | 1 |
| severe | boss final (94 000 PV) | Grand Recycleur | 27:00 | 19 | 780 s (2 coupés à 40:00) | 265 | 0,33 | 35 |

« DPS au contact » : dégâts au boss divisés par le temps passé vivant à moins de 7 m de lui. « Part au contact » :
part du combat passée là. Ne compte que les coups portés au boss. « n=2 » : la graine 1 du Fantassin a été jouée par
une version de l'outil qui ne mesurait pas encore le contact. Cibles du GDD Boss scriptés : 60 à 90 s aux deux premiers
créneaux, 120 à 180 s pour le boss final. Les combats coupés par le plafond de 40:00 comptent pour 780 s au plus dans
les médianes. Demain-9 est le cas le plus propre (au contact 90 à 98 % du temps, 0 ou 1 mort au 1er boss) et reste
deux fois plus lent que le Fantassin sur le Contremaître (136 et 141 s contre 53 et 65 s).

### Puissance : mesure face au modèle

DPS sur cible unique prévu par `tests/balance/balance_model.gd` (`tools/balance/dps_modele.gd`, 40 parties simulées) :

| Héros | « moyen test » (sans forge ni Failles) 10,5 / 20,5 / 26 min | « moyen réel » (forge et Failles) 10,5 / 20,5 / 26 min |
|---|---|---|
| Fantassin | 175 / 361 / 531 | 240 / 591 / 895 |
| Brèche | 205 / 440 / 684 | 259 / 697 / 1 103 |
| Sévère | 194 / 406 / 592 | 258 / 676 / 1 064 |
| Demain-9 | 218 / 447 / 625 | 265 / 641 / 948 |

Le modèle voit les quatre héros à ±12 % l'un de l'autre, et c'est lui qui fixe les PV des boss
(`boss_ttk_test.gd` : durée = PV ÷ (DPS « moyen réel » × 0,6)). La mesure dit autre chose :

- **Fantassin** : le bot, sans forge, dépasse le modèle « moyen test » (244 contre 175 au 1er boss, 713 contre 531 au
  boss final). Ses combats tombent dans la cible ou juste au-dessus.
- **Brèche, Demain-9, Sévère** : 33 à 50 % du DPS prévu sur cible unique (80 à 102 au 1er boss pour 194 à 218 prévus).
  Attention : le modèle place ce combat à 10,5 min, le boss arrive vers 8 min (voir plus bas), ce qui gonfle l'écart
  au 1er créneau ; il reste au 2e et au dernier.
- **En vague**, les quatre font presque jeu égal : DPS moyen des vagues 12 à 15, toutes cibles confondues, de 110
  (Sévère) à 140 (Brèche), Fantassin 126. L'écart porte sur la cible unique, donc sur les boss.

### Rythme des vagues

- Une vague s'arrête au plus tard à 65 s (`arena_waves.json > wave_duration`, `wave_manager.gd` l. 481) : 58 % des
  vagues 10 à 12 et 74 % des vagues 13 à 19 vont au bout de leurs 65 s, et les ennemis restants s'ajoutent à la suivante.
- **En solo, le 1er boss n'arrive jamais à 10:00** : il vient après la vague 8 et sa pause, au plus tard vers 9:33
  (5 s + 8 × 65 s + 8 × 6 s), 9:51 avec trois Failles ouvertes (pause de 12 s ; le bot n'en ouvre pas). Mesuré : 7:24
  à 8:14 (médianes), 9:08 au plus tard. Le modèle des tests place ce combat à 10,5 min, donc avec 20 à 30 % de
  puissance de trop pour un joueur qui nettoie vite. En coop, les pauses sont plus longues et 10:00 peut jouer.

### Ce qui blesse le héros (les 12 parties)

Projectiles ou zones dont l'auteur a disparu (Tireurs, crachats et zones des boss) 41 %, Grand Recycleur 21 %, Tank 16 %,
autres ennemis 10 %, Contremaître, Pétard et Mère-Crachat 4 % chacun.

## Ce que je n'ai pas changé, et pourquoi

Aucune valeur de jeu n'est modifiée. Les mesures désignent un vrai problème (Brèche, Demain-9 et Sévère tapent deux fois
moins fort que prévu sur un boss), mais deux causes restent possibles et ne se corrigent pas de la même façon :

1. le modèle surestime le DPS sur cible unique de ces trois kits (le jeu est bon, les PV des boss sont mal calibrés pour
   eux) ;
2. le bot joue mal ces kits (rythme d'appui, distance, tessons et croissants de Sévère qui ratent une cible mobile).

Baisser les PV des boss sur ces seules mesures rendrait les combats trop courts au Fantassin ; monter les dégâts des
trois héros touche leur identité. Le bot meurt aussi bien trop souvent pour juger les morts d'un humain.

## Propositions (à choisir)

| Option | Changement | Effet attendu | Risque |
|---|---|---|---|
| **A — recommandée** | 1) Ajouter à `partie_mesuree.gd` un essai au mannequin : DPS brut de chaque kit sur une cible immobile, à niveau et objets égaux, comparé à `rotation_dps` du modèle. 2) Une partie à la main avec Brèche ou Demain-9, graine 1 (elle tire le Contremaître en 1er) : noter la durée du 1er boss. Au-delà de 90 s avec un écart du même ordre au mannequin, appliquer B. 3) Recaler `boss_ttk_test.gd` sur les heures réelles d'arrivée (8 / 19 / 25,5 min au lieu de 10,5 / 20,5 / 26), changement de test seulement. | Tranche entre « le modèle se trompe » et « le bot joue mal ces kits ». | Le test recalé sur 8 min peut passer au rouge : c'est l'écart réel, à corriger par les valeurs, pas par la plage. |
| B | Dégâts sur cible unique de Brèche, Demain-9 et Sévère : +30 % sur leurs coups et compétences (données des kits, `heroes/<id>.json`), ou un bonus contre les boss (code nouveau), et recalage du modèle sur la mesure. | Combats de boss environ un quart plus courts pour ces trois héros, sans toucher au Fantassin ; pas encore dans la cible. | Change le ressenti de trois héros, et +30 % partout les rend plus forts en vague où ils sont déjà au niveau du Fantassin. |
| C | PV des 2e et dernier créneaux −25 % (`mid_boss_health[1]` 30 500 → 23 000, `grand_recycleur.health` 94 000 → 70 000). | Boss plus courts pour tous. | Le Fantassin tue le boss final en ≈ 100 s, sous la cible de 120 s ; l'écart entre héros reste. |

## Limites

- Mesuré sur `main` à `bcd4297`, avant l'esquive lue (#167), la projection contre un mur (#168) et les portes de
  vagues (#165, pas encore fusionnée) : à relancer après ces changements, qui touchent le dash, le recul et l'arrivée
  des ennemis.
- Une seule arène (Cour), mode solo, difficulté normale ; Radôme et coop non mesurés.
- Sans forge ni autels ni choix de carte réfléchi : la puissance mesurée est un plancher.
- Le bot recule parfois contre un mur ou dans la zone qui brûle au bord de l'arène du Grand Recycleur : une partie des
  morts de Sévère et de Brèche vient de là.
