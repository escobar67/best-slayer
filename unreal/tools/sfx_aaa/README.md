# Bruitages Unreal, montés avec de vraies banques pro

260 événements, 969 fichiers. Rien de Godot n'est modifié : `Data/audio_refonte.json` passe après `audio_cues.json` et ne change que les fichiers joués.
Bus, priorité, délai et calage restent ceux d'avant ; le volume est recalculé pour que le niveau en jeu soit celui voulu.

## Les sons ne sont pas dans le dépôt

Le dépôt est public, et les licences (Sonniss GDC, BOOM Library, Flame Sound, 99Sounds) autorisent le jeu mais pas la diffusion des sons seuls, même retouchés.
Git garde les recettes et les outils. Les sons finis voyagent dans un pack : `bruitages-ue-pro.zip`, à décompresser dans `unreal/BestSlayer/`, puis `import_audio.py`.
Sans le pack, le jeu joue les anciens sons, sans erreur. Retour arrière : supprimer `Data/audio_refonte.json`.

## La règle

Une prise pro mène et reste presque intacte ; une ou deux autres lui donnent du corps ou du détail. Aucune synthèse, aucune halle ajoutée, aucune balance forcée.
On coupe, on aligne sur le choc, on varie un peu la hauteur, on fait céder le grave pour les petites enceintes, on pose une chute naturelle, on limite.
La première version (prises CC0 et synthèse) a été refusée : « ça fait vraiment très IA ».

**Un coup se juge entier.** Le jeu joue ensemble l'arme qui passe, l'arme qui touche et la matière de la cible (`claque`, `masse`, ou `imp_<boss>`).
L'arme claque et s'efface vite, puis la matière prend la suite et dit ce que l'on a touché. `coup` = niveau en jeu, `chute` = descente minimale en dB par
seconde (grave, aigu) : sans elle, le rebond d'une tôle s'entend comme un second coup. `coup.py` rend ce mélange.

**Une annonce de boss** part net, ne se tait jamais (`tend` : une matière tenue qui monte) et ne ressemble à aucune autre du même boss (`check_sounds.py`).

**Aucun « ding » quand on frappe.** Juan David, 31/12 : « quand tu frappes un ennemi, il y a un ding qui est très insupportable ». C'était `rebond_1` à `rebond_3` (frappe au
rebond, une note pure par clic, 70 dB au-dessus de ses voisines) et `crit` (74 dB). `mate` étouffe toute raie qui survit au choc dans les événements de `SANS_DING`
(`construire.py`), `controle.py --prises` refuse plus de 22 dB (`tinte`). Ne jamais remettre de cloche, de verre ni de note tenue sur un son qui part à chaque coup.

- **Fantassin** acier ; **Sévère** feu ; **Demain-9** tonnerre et arcs ; **Brèche** pierre et fer.
- **Contremaître** enclume, chaînes ; **Grand Recycleur** tôle, presse ; **Mère-Crachat** chair, gorge ; **Astrarique** gong, verre, vide.
- **Récompenses** : métal précieux et cloches, dans les menus seulement. `CREDITS.md` liste les prises.

## Refaire les sons

```
export BS_BANQUE=/chemin/banque      sn/ (Sonniss, noms « 0042__… »), pc/ (banque du projet), index.json (coups trouvés dans chaque prise)
python3 unreal/tools/sfx_aaa/indexer.py $BS_BANQUE               une fois : range la banque
python3 unreal/tools/sfx_aaa/construire.py [mot…]               rend les sons et la table (50 s)
python3 unreal/tools/sfx_aaa/comparer.py --montage x.ogg mot…   ancien puis nouveaux, à écouter
python3 unreal/tools/sfx_aaa/coup.py --combat x.ogg faucheur    vrais enchaînements sur une cible, anciens puis nouveaux
python3 unreal/tools/sfx_aaa/controle.py --prises               clics, attaques, seconds coups, jumeaux, petites enceintes
python3 unreal/tools/sfx_aaa/controle.py check_sounds.py        contrôle du projet avec les nouveaux sons
python3 unreal/tools/sfx_aaa/controle.py check_melee_mix.py     danger audible dans la mêlée (2 min)
```

Changer un son : sa ligne dans `recettes_pro.py`. `L("592 1232", -4, d=0.3)` = ces prises à tour de rôle, 4 dB dessous, 0,3 s gardées après le choc.

## Le juge

Demandé par Juan David : « il faut un juge pour les sfx, qui va juger la qualité pour un jeu AAA ». Aucun de ces avis n'est une oreille humaine.

1. `juge.py DOSSIER --cle AILLEURS.json` : un réseau d'écoute (YAMNet, Google) entend tous les sons ; anciens, refusés, nouveaux et vraies prises pro sont mélangés sous des lettres.
2. Un relecteur neuf reçoit le dossier, jamais la clé, et note chaque lot sur 10 : 5 petit jeu, 7 bon indépendant, 8 pro, 9 AAA. Critères : matière reconnue tout de suite,
   impact, richesse, fin naturelle, variété des prises, pas de goût synthétique. Sous 8 : corriger, puis rejuger avec un autre relecteur.
3. `oreille.py` : un classeur calé sur le refus de Juan David dit combien de sons tombent du côté des prises pro.

| 31/12/2026 | Anciens | Version refusée | Version actuelle |
|---|---|---|---|
| Relecteur à l'aveugle, 1er passage | 5,8 | 7,1 | 5,8 |
| 2e passage | 6,0 | 6,9 | 7,1 |
| 3e passage | 5,7 | 6,9 | **7,4** |
| Côté pro (`oreille.py`, juste à 91 %) | 44 % | 4 % | 39 % |

Coups complets (`juge.py --coups`) et boss, le 31/12 au soir. Deux relecteurs neufs l'un après l'autre, à ± 1 point ; « avant » = la 4e version (19 h 20 UTC) :

| Second relecteur | Anciens | Avant | 5e version |
|---|---|---|---|
| Monstre de fer | 6,5 | 6, tinte | **7,5** |
| Monstre de chair, d'os, de roche, de verre | 6,5 | 7,5 | **7,5** |
| Boss de métal | 6 | 6, tinte | **7,5** |
| Boss de chair ou de verre | 5,5 | 7 | **7,5** |
| Impacts de boss | 5 | - | **7,5** |
| Attaques de boss | 4,5 | - | **7** |
| Voix et phases de boss | 3,5 | - | **6,5** |
| Annonces d'attaque des boss | 4 | 5 (autre relecteur) | **7** |

Pas encore 8. Il reste, selon eux : un fer mat mieux reconnu (on entend parfois une porte), chair et os trop proches, l'élan de l'arme qui couvre l'impact sur la chair,
des cris de boss sans sommet net, trop peu de prises pour les annonces.

- **Prises choisies par la mesure** : chaque prise de la banque a été essayée dans la vraie recette, et gardée si le réseau y entend le geste voulu (grognement, enclume, vapeur, scie).
- **Largeur** : grave au centre, reste ouvert (`large`), éclats différents à gauche et à droite (`eclats`). Dans Unreal, `StereoSpread` les garde ouverts.
- **Claque détachée** (`detache`), **infra-grave bref** (`GRAVE`), **queue du lieu** (`SALLE`, presque muette sur le fer : derrière du métal amorti elle s'entend comme une détonation).
- **Annonces** (`comble`) : la matière déjà là remonte entre les deux temps ; deux attaques d'un même boss restent à 0,28 d'écart au moins (`check_sounds.py`).

**Limite connue** : le relecteur voit des images et des mesures. Il a donné 7 à la version refusée et 5 aux prises pro brutes (plus longues qu'un son de jeu).
Sa note sert à trouver des défauts, pas à dire que c'est AAA. Point faible des deux juges : chocs très courts et pas de géant (21 à 25 % côté pro).

## Laissés tels quels

247 événements environ : annonces des ennemis ordinaires, voix, musique, ambiances, pas ordinaires et tenues, cloches du Bourdon, portes cinématiques.
