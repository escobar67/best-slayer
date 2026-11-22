extends RefCounted
## Contour à la couleur du joueur (GDD Multijoueur PVE L5, CA-14 ; 2026-11-22) : en coop, chaque héros est cerné de la
## couleur de son emplacement (J1 blanc cassé, J2 vert menthe, J3 gris-bleu, J4 corail clair, hors couleurs réservées)
## pour qu'on le reconnaisse dans la mêlée depuis la caméra de jeu. Contour par tampon de stencil (Godot 4.5+ :
## `BaseMaterial3D.stencil_mode = STENCIL_MODE_OUTLINE`) : seule la silhouette est cernée, sans l'ancienne coque
## inversée qui traversait les maillages (toon.gd). Posé sur les matériaux du MODÈLE du héros seulement (ni auras ni
## effets). Épaisseur : `arena_waves.json > player_outline.thickness` (m).
##
## Exemple : `PlayerOutline.apply(hero._model_mats, PlayerColors.of(2, waves), 0.025)` ; épaisseur 0 : contour retiré.


## Pose (ou retire, `thickness` ≤ 0) le contour de couleur `color` sur les matériaux `mats` (BaseMaterial3D propres au
## héros : `Toon.stylize` les a dupliqués). Les autres matériaux sont ignorés. Renvoie le nombre de matériaux touchés.
static func apply(mats: Array, color: Color, thickness: float) -> int:
	var n := 0
	for m: Variant in mats:
		if not (m is BaseMaterial3D):
			continue
		var mat := m as BaseMaterial3D
		if thickness <= 0.0:
			mat.stencil_mode = BaseMaterial3D.STENCIL_MODE_DISABLED
		else:
			mat.stencil_mode = BaseMaterial3D.STENCIL_MODE_OUTLINE
			mat.stencil_color = color
			mat.stencil_outline_thickness = thickness
		n += 1
	return n
