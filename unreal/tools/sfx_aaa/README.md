# Bruitages Unreal, montés avec de vraies banques pro

223 événements, 864 fichiers. Rien de Godot n'est modifié : `Data/audio_refonte.json` passe après `audio_cues.json` et ne change que les fichiers joués.
Volume, bus, priorité, délai et calage restent ceux d'avant.

## Les sons ne sont pas dans le dépôt

Le dépôt est public, et les licences (Sonniss GDC, BOOM Library, Flame Sound, 99Sounds) autorisent le jeu mais pas la diffusion des sons seuls, même retouchés.
Git garde les recettes et les outils. Les sons finis voyagent dans un pack : `bruitages-ue-pro.zip`, à décompresser dans `unreal/BestSlayer/`, puis `import_audio.py`.
Sans le pack, le jeu joue les anciens sons, sans erreur. Retour arrière : supprimer `Data/audio_refonte.json`.

## La règle

Une prise pro mène et reste presque intacte ; une ou deux autres lui donnent du corps ou du détail. Aucune synthèse, aucune halle ajoutée, aucune balance forcée.
On coupe, on aligne sur le choc, on varie un peu la hauteur, on fait céder le grave pour les petites enceintes, on pose une chute naturelle, on limite.
La première version (prises CC0 et synthèse) a été refusée : « ça fait vraiment très IA ».

- **Fantassin** acier ; **Sévère** feu ; **Demain-9** tonnerre et arcs ; **Brèche** pierre et fer.
- **Contremaître** enclume, chaînes ; **Grand Recycleur** tôle, presse ; **Mère-Crachat** chair, gorge ; **Astrarique** gong, verre, vide.
- **Récompenses** : métal précieux et cloches. `CREDITS.md` liste les prises.

## Refaire les sons

```
export BS_BANQUE=/chemin/banque      sn/ (Sonniss, noms « 0042__… »), pc/ (banque du projet), index.json (coups trouvés dans chaque prise)
python3 unreal/tools/sfx_aaa/indexer.py $BS_BANQUE               une fois : range la banque
python3 unreal/tools/sfx_aaa/construire.py [mot…]               rend les sons et la table (25 s)
python3 unreal/tools/sfx_aaa/comparer.py --montage x.ogg mot…   ancien puis nouveaux, à écouter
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

**Limite connue** : le relecteur voit des images et des mesures. Il a donné 7 à la version refusée et 5 aux prises pro brutes (plus longues qu'un son de jeu).
Sa note sert à trouver des défauts, pas à dire que c'est AAA. Point faible des deux juges : chocs très courts et pas de géant (21 à 25 % côté pro).

## Laissés tels quels

Annonces de danger, voix, musique, ambiances, pas ordinaires et tenues, cloches du Bourdon, portes cinématiques.
