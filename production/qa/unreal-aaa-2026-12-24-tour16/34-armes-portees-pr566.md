# Armes portées de Sévère et Brèche, PR 566 (afb8ca84)

Planche de l'auteur regardée, puis le Rempart droit rendu de près sous trois angles, ancien modèle en haut, nouveau en bas : `34-rempart-avant-apres.jpg`. Rendus Blender, pas Unreal. `check_models.py` : 53 entrées, 0 écart. Nœuds, axes et échelles inchangés.

## Sévère : 7, à fusionner

L'éclat porté a la silhouette et la matière de la vitrine. À la distance de jeu, le croissant se lit de face ; vu par la tranche il reste une barre sombre à braises, plus visible que l'ancien trait. La largeur de 0,27 m convient : l'éclat reste dégagé du corps et ne porte aucune collision.

## Brèche : 5, à ne pas fusionner

Le nouveau Rempart est en dessous de l'ancien. À la distance de jeu, l'ancien se lit comme un morceau de forteresse taillé ; le nouveau, comme une coque lisse couverte d'un motif de briques.

- [P2][certain] **R83 — Le nouveau Rempart perd le volume et la silhouette de la vitrine** — la vitrine a de gros blocs biseautés, un flanc épais à arcades profondes et un bout large et coupé net. Le modèle est une coque mince et courbe, qui finit en griffe ; briques et joints sont peints à plat, de taille presque égale partout. Correction : bandeau épais en relief, grandes arcades, bout large, une douzaine de blocs vraiment sculptés, joints plus fins et irréguliers. Critère : même contour que la vitrine en silhouette noire, au même angle.
- [P2][certain] **R84 — La doublure ressemble à du carrelage bleu** — grille régulière et bleu clair sous la lumière froide, grande surface vue de dos par le joueur. Le bleu saturé est réservé à la foudre. Vitrine : fer sombre, plaques et traverses en relief. Correction : fer presque neutre et foncé, deux ou trois traverses en volume, rivets.
- [P3][certain] **R85 — La gemme est un aplat violet** — de près, ni facettes ni cœur lumineux ; l'ancienne et la vitrine en ont. Correction : facettes en géométrie, éclat au centre.

Retirer l'ivoire de Godot est juste sur le principe, puisque la couleur vient alors des cartes. Mais le grès obtenu est plus rose et plus foncé que la tenue crème du héros, et les joints bruns le salissent de loin. À éclaircir avec la reprise.

Avis : fusionner Sévère seul, garder l'ancien Rempart et son ivoire en attendant.
