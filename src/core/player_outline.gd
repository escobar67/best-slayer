extends RefCounted
## Contour à la couleur du joueur (GDD Multijoueur PVE L5, CA-14 ; 2026-11-22) : en coop, chaque héros est cerné de la
## couleur de son emplacement (J1 blanc cassé, J2 vert menthe, J3 gris-bleu, J4 corail clair, hors couleurs réservées)
## pour qu'on le reconnaisse dans la mêlée depuis la caméra de jeu. Contour par tampon de stencil (Godot 4.5+ :
## `BaseMaterial3D.stencil_mode = STENCIL_MODE_OUTLINE`) : seule la silhouette est cernée, sans l'ancienne coque
## inversée qui traversait les maillages (painted_look.gd). Posé sur les matériaux du MODÈLE du héros seulement (ni auras ni
## effets). Épaisseur : `arena_waves.json > player_outline.thickness` (m).
##
## Exemple : `PlayerOutline.apply(hero._model_mats, PlayerColors.of(2, waves), 0.025)` ; épaisseur 0 : contour retiré.
##
## Silhouette à travers les ennemis (chantier « voir son héros dans la mêlée », 2026-11-23) : avec `xray` non vide, une
## passe `assets/shaders/hero_xray.gdshader` est chaînée après la passe de contour : là où le héros est caché (ennemi,
## décor devant lui), sa forme reste visible en remplissage léger et liseré à la couleur du joueur. Le contour en solo
## et cette silhouette se coupent par `feedback.json > hero_readability.enabled`.
##   PlayerOutline.apply(mats, couleur, 0.03, {"fill_alpha": 0.18, "rim_alpha": 0.7})


const XRAY_SHADER := preload("res://assets/shaders/hero_xray.gdshader")
## Méta posée sur le matériau du modèle : la passe de silhouette qu'on y a chaînée.
const XRAY_META := &"hero_xray_pass"


## Pose (ou retire, `thickness` ≤ 0) le contour de couleur `color` sur les matériaux `mats` (BaseMaterial3D propres au
## héros : `PaintedLook.stylize` les a dupliqués). Les autres matériaux sont ignorés. Renvoie le nombre de matériaux touchés.
## `xray` (facultatif) : {"fill_alpha", "rim_alpha", "rim_power"} ajoute la silhouette vue à travers ce qui cache le
## héros ; vide = pas de silhouette.
static func apply(mats: Array, color: Color, thickness: float, xray: Dictionary = {}) -> int:
	var n := 0
	for m: Variant in mats:
		if not (m is BaseMaterial3D):
			continue
		var mat := m as BaseMaterial3D
		if thickness <= 0.0:
			mat.stencil_mode = BaseMaterial3D.STENCIL_MODE_DISABLED
			mat.remove_meta(XRAY_META)
		else:
			mat.stencil_mode = BaseMaterial3D.STENCIL_MODE_OUTLINE
			mat.stencil_color = color
			mat.stencil_outline_thickness = thickness
			_chain_xray(mat, color, xray)
		n += 1
	return n


## Chaîne (ou retire) la passe de silhouette après la passe de contour que le moteur a créée pour `mat`. Le contour
## par stencil écrit la référence 1 là où le modèle est visible : la silhouette lit « différent de 1 ».
## Vérifié sur Godot 4.7.2 (2026-11-23) : avec STENCIL_MODE_OUTLINE, `next_pass` est la passe de contour du moteur, et
## une passe chaînée derrière elle se dessine (capture `production/qa/evidence/melee-*-apres-2026-11-23.jpg`). Le test
## `hero_readability_test.gd` échoue si une version du moteur change ce comportement.
static func _chain_xray(mat: BaseMaterial3D, color: Color, xray: Dictionary) -> void:
	var outline_pass := mat.next_pass
	if outline_pass == null:
		return
	if xray.is_empty():
		outline_pass.next_pass = null
		mat.remove_meta(XRAY_META)
		return
	var pass_mat: ShaderMaterial = mat.get_meta(XRAY_META) if mat.has_meta(XRAY_META) else null
	if pass_mat == null:
		pass_mat = ShaderMaterial.new()
		pass_mat.shader = XRAY_SHADER
		mat.set_meta(XRAY_META, pass_mat)
	pass_mat.set_shader_parameter("tint", Color(color, 1.0))
	pass_mat.set_shader_parameter("fill_alpha", float(xray.get("fill_alpha", 0.1)))
	pass_mat.set_shader_parameter("rim_alpha", float(xray.get("rim_alpha", 0.65)))
	pass_mat.set_shader_parameter("rim_power", float(xray.get("rim_power", 2.0)))
	outline_pass.next_pass = pass_mat


## Passe de silhouette chaînée sur `mat` (null si aucune) : pour les tests et les captures.
static func xray_pass(mat: BaseMaterial3D) -> ShaderMaterial:
	if mat == null or mat.next_pass == null:
		return null
	return mat.next_pass.next_pass as ShaderMaterial
