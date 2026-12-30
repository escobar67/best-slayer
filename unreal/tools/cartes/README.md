# Images des cartes, des mutateurs et des arènes

## La direction, en dix lignes : « l'objet pris sur le fait »

1. Une image = un seul objet forgé, montré à l'instant où son effet se produit. Jamais un pictogramme, jamais une scène.
2. L'objet appartient au jeu : quand l'arme, le bouclier ou la basket existe en 3D, c'est ce modèle qui pose.
3. Matière commune : fer noir usé, arêtes ébréchées qui accrochent la lumière, laiton aux rivets, bois et cuir quand il le faut.
4. Lumière commune : la forge en haut à gauche, chaude ; la nuit derrière à droite, froide. Elle ne change jamais de place.
5. Une seule énergie par image, qui sort d'un seul endroit de l'objet. Pas de halo rond ni de néon : éclats, traits de brosse cassés, éclairs.
6. Couleurs réservées : rouge corps à corps, vert acide tirs, orange feu, bleu foudre, violet Faille, or récompenses. S'y ajoutent
   la sève (vitalité), le turquoise (canalisation), l'ivoire (vitesse, frottement), l'acier froid (armure), le givre (recharge), le cyan des lames du Fantassin.
7. La rareté charge l'objet : même carte plus rare = même objet, plus nombreux ou plus déchaîné. Le nombre peint est celui de l'effet.
8. Le fond reste transparent : la carte pose derrière un mur peint (`fond.png`) teinté à la rareté, qui reste donc lisible d'un coup d'œil.
9. Même pinceau pour toutes : touches à plat, trait d'encre interrompu, contraste des grandes masses, grain, bords libres.
10. Une image se juge à 198 px de haut, à côté de deux autres : silhouette d'abord, couleur ensuite, détail en dernier.

Trois règles ajoutées après le premier jugement :
- Légendaires et Uniques : une forte diagonale, l'objet en pleine action, un seul point clair (matière chargée à `VIF` = 9, le reste au plus à 5).
- L'anneau de brosse (`T.onde`) est réservé aux effets qui touchent vraiment une zone. Ailleurs : traînée, éclats, éclair, flammes.
- L'effet neutre (pari, règle de course) reste ivoire ou acier : une couleur réservée annoncerait un effet que la carte n'a pas.

## D'où viennent les images

| Images | Origine |
|---|---|
| Emblèmes `puissance`, `cadence`, `armure`, `canalisation`, `vitalite` | Peints par Juan David avec Gemini (`production/HANDOFF.md`, 2026-12-15), dans `assets/ui/cards` ; ici retouchés (teinte, grain, cadrage) par `cartes.py reprendre` |
| Les autres `emblem_*.png`, dont `recharge` | Objets modelés et peints par ces scripts ; les armes, le bouclier, la basket et les sceaux sont les modèles 3D du jeu |
| `Data/forge/mut_*.png` (24 mutations) | Objets modelés et peints comme les cartes (`recettes_forge.py`, noms `forge_*`) ; plus aucun montage |
| `petit/*.png` | La même image que la grande, redessinée pour les cases de 32 à 64 px ; une recette `nom~` donne un objet plus simple quand le grand est trop riche |
| `Data/maps/*.jpg` | Rendus hors moteur des vraies arènes (`vues_arenes.py`, et l'aperçu de `unreal/tools/arena/cour`), repeints par `arenes.py` |

## Faire une image

    python3 -m venv /tmp/cartes && /tmp/cartes/bin/pip install bpy numpy scipy Pillow OpenEXR pyoxipng shapely
    /tmp/cartes/bin/python unreal/tools/cartes/cartes.py rendre  /tmp/rendus ma_carte
    /tmp/cartes/bin/python unreal/tools/cartes/cartes.py peindre /tmp/rendus ma_carte

- La recette tient en une fonction : l'objet, puis ce que l'énergie fait derrière et devant. `recettes.py` porte les formes communes,
  `recettes_action.py` les légendaires, les Uniques, les cartes neutres et les seize pièces de kit, `recettes_forge.py` les mutations de
  geste, `recettes_heros.py` et `recettes_autres.py` le reste.
- Matières (`studio.py`) : fer, acier, laiton, bois, cuir, os, drap, pierre, cendre, obsidienne, verre, givre, et la rouille seulement quand la carte en parle.
  L'usure se groupe par zones ; `plaque` porte d'elle-même un filet gravé (`grave=False` pour l'ôter).
  `focale` (110 par défaut) : plus courte, l'objet fonce vers l'œil.
- `peindre` écrit deux fichiers : 384 px, et `petit/` à 112 px (objet agrandi, contour épais, sans étincelles). Regarder les deux, à 384 et à 32 px.
- Une image déjà peinte ailleurs prend la même finition avec `cartes.py reprendre DOSSIER nom`.
- L'image d'une carte s'inscrit dans `unreal/BestSlayer/Data/reglages/ui/cards/card_art.json` (`items`, `uniques`, `mutators`, `renamed`).
  Sans ce fichier, le jeu reprend les images d'`assets/ui/cards`. `check_embarque.py` refuse une clé sans image, une image sans petite version et un PNG gris.
- Les arènes : `vues_arenes.py SOURCES` rend la Fonderie, le Radôme et l'arène de duel, puis `arenes.py SOURCES` les repeint. Les noms de fichiers attendus
  sont dans `arenes.py > VUES`, les images branchées dans `unreal/BestSlayer/Data/reglages/ui/maps/map_art.json`.
- Tout est calculé ici, sans service extérieur : même graine, même image.
