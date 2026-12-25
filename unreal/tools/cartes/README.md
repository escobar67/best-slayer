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

Référence de la main : les six images de famille (`puissance`, `cadence`, `armure`, `canalisation`, `recharge`, `vitalite`).

## Faire une image

    python3 -m venv /tmp/cartes && /tmp/cartes/bin/pip install bpy numpy scipy Pillow OpenEXR
    /tmp/cartes/bin/python unreal/tools/cartes/cartes.py rendre  /tmp/rendus ma_carte
    /tmp/cartes/bin/python unreal/tools/cartes/cartes.py peindre /tmp/rendus ma_carte

- La recette tient en une fonction (`recettes.py`, `recettes_heros.py`, `recettes_autres.py`) : l'objet, puis ce que l'énergie fait derrière et devant.
- Une image déjà peinte ailleurs prend la même finition avec `cartes.py reprendre DOSSIER nom`.
- L'image d'une carte s'inscrit dans `unreal/BestSlayer/Data/reglages/ui/cards/card_art.json` (`items`, `uniques`, `mutators`, `renamed`).
  Sans ce fichier, le jeu reprend les images d'`assets/ui/cards`. `check_embarque.py` refuse une clé sans image.
- Les arènes : `arenes.py SOURCES`, à partir de vues des vraies arènes, listées dans `unreal/BestSlayer/Data/reglages/ui/maps/map_art.json`.
- Aucun service extérieur : modèles du jeu, formes modelées par script, peinture par script. Même graine, même image.
