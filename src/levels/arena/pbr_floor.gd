extends RefCounted
## Sol PBR des arènes (rendu AAA, 2026-12-07) : crée le matériau `assets/shaders/pbr_floor.gdshader` à partir d'un bloc
## de données (`arena_fonderie.json > floor`) : jeux de textures de la bibliothèque CC0 (`assets/textures/pbr/`), teinte,
## rugosité, plaques encastrées, humidité en bordure. Présentation seulement : aucune collision ni règle de jeu n'en dépend.
##
##   var mat := PbrFloor.make(GameData.get_domain("arena_fonderie").get("floor", {}))   # null si le bloc est absent

const SHADER := preload("res://assets/shaders/pbr_floor.gdshader")
## Bruit de valeur partagé (R, G, B = trois bruits indépendants), celui du sol de la Cour
const NOISE := preload("res://assets/textures/arena/macro.png")
## Cartes d'un jeu de textures → suffixe de l'uniforme (`<préfixe>_<suffixe>`) ; fichier `<dossier>/<carte>.jpg`
const MAPS := {
	"albedo": "albedo", "normal": "normal", "rough": "rough", "ao": "ao", "height": "height", "metal": "metal", "mask": "mask",
}
## Réglages numériques du bloc → uniformes du shader (même nom)
const FLOATS := [
	"stone_m", "stone_normal_strength", "center_contrast", "edge_contrast", "contrast_inner", "contrast_outer",
	"metal_metallic", "rough_min", "rough_max", "metal_m", "metal_saturation", "inlay_cell",
	"inlay_size", "inlay_chance", "inlay_clear_half", "inlay_rim", "saturation", "value", "macro_variation",
	"stain_dark", "ao_strength", "edge_width", "edge_dark", "wet_amount", "wet_center", "wet_inner", "wet_outer",
	"damp_dark", "damp_rough", "puddle_level", "puddle_spread", "puddle_dark", "puddle_rough", "grate_m", "grate_frame",
	"parallax_depth", "crevice_dark", "crevice_height", "tone_variation", "wear_polish",
]
const COLORS := ["tint", "metal_tint", "pit_color", "crevice_tint"]


## Chemin de chaque carte présente d'un jeu de textures (dossier `res://…/`). Carte absente : clé absente.
## Exemple : `maps_in("res://assets/textures/pbr/sol_dalles_chateau/")["normal"]` → « …/normal.jpg ».
static func maps_in(dir: String) -> Dictionary:
	var out := {}
	for k: String in MAPS:
		var path := dir.path_join(MAPS[k] + ".jpg")
		if ResourceLoader.exists(path):
			out[k] = path
	return out


## Matériau du sol décrit par `cfg` ; null si `cfg` est vide ou si la pierre n'a pas de couleur (le sol procédural de
## l'appelant reste alors en place). `edge_half` : demi-côté de la cour (suie au pied des murs, 0 = aucune).
static func make(cfg: Dictionary, edge_half := 0.0) -> ShaderMaterial:
	if cfg.is_empty() or not bool(cfg.get("enabled", true)):
		return null
	var stone := maps_in(str(cfg.get("stone", "")))
	if not stone.has("albedo"):
		return null
	var mat := ShaderMaterial.new()
	mat.shader = SHADER
	mat.set_shader_parameter("macro_tex", NOISE)
	_bind(mat, "stone", stone)
	_bind(mat, "metal", maps_in(str(cfg.get("metal", ""))))
	_bind(mat, "grate", maps_in(str(cfg.get("grate", ""))))
	for k: String in FLOATS:
		if cfg.has(k):
			mat.set_shader_parameter(k, float(cfg[k]))
	for k: String in COLORS:
		if cfg.has(k):
			mat.set_shader_parameter(k, Color(str(cfg[k])))
	mat.set_shader_parameter("wet_square", bool(cfg.get("wet_square", true)))
	mat.set_shader_parameter("edge_half", edge_half + float(cfg.get("edge_offset", 0.0)) if edge_half > 0.0 else 0.0)
	return mat


static func _bind(mat: ShaderMaterial, prefix: String, maps: Dictionary) -> void:
	for k: String in maps:
		mat.set_shader_parameter(prefix + "_" + k, load(maps[k]))
