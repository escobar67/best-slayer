extends RefCounted
## Matériaux de la Cour des Astres Morts (chantier arène, 2026-11-14), partagés par le relief (`arena_terrain.gd`)
## et le décor (`arena_cour.gd`). Créés une fois par arène : un même matériau = un seul lot après StaticBatch.
## Décor désaturé (bible artistique §4) : draperies brun bordeaux éteint (périphérie seulement ; le rouge est réservé au
## danger corps à corps, audit du 2026-12-04, point 26), bronze terne. Teinte des draperies : `arena_layout.json >
## decor_colors > cloth`.

const GameData := preload("res://src/core/game_data.gd")
## Teinte des draperies si les données manquent (même valeur que `arena_layout.json > decor_colors > cloth`)
const CLOTH_FALLBACK := "#2E2522"

const FLOOR_SHADER := preload("res://assets/shaders/arena_floor.gdshader")
const STONE_SHADER := preload("res://assets/shaders/arena_stone.gdshader")
const FLAT_SHADER := preload("res://assets/shaders/arena_decor_flat.gdshader")
const CLOTH_SHADER := preload("res://assets/shaders/arena_decor_cloth.gdshader")
const DALLES_ALBEDO := preload("res://assets/textures/arena/dalles_albedo.png")
const DALLES_NORMAL := preload("res://assets/textures/arena/dalles_normal.png")
const DALLES_ROUGH := preload("res://assets/textures/arena/dalles_rough.png")
const PIERRE_ALBEDO := preload("res://assets/textures/arena/pierre_albedo.png")
const PIERRE_NORMAL := preload("res://assets/textures/arena/pierre_normal.png")
const PIERRE_ROUGH := preload("res://assets/textures/arena/pierre_rough.png")
const MACRO := preload("res://assets/textures/arena/macro.png")
const PbrFloor := preload("res://src/levels/arena/pbr_floor.gd")

## Sol de dalles sombres (centre assombri)
var floor_mat: ShaderMaterial
## Pierre claire de la périphérie (arcades, colonnes, balustrades)
var stone_pale: ShaderMaterial
## Pierre des éléments du centre (estrades, socles, fûts) : plus sombre que la périphérie, plus claire que le sol
var stone_mid: ShaderMaterial
## Pierre lointaine (tours, îles) : sans détail fin. Gris quasi neutre : pas de désaturation progressive (sans effet).
var stone_far: StandardMaterial3D
## Draperies, bronze, cire : matériaux unis qui suivent la désaturation progressive du décor (`decor_saturation`,
## audit du 2026-12-04, point 14) ; même rendu que leurs anciens StandardMaterial3D à saturation 1.
var cloth: ShaderMaterial
var bronze: ShaderMaterial
## Fer presque noir et neutre : pas de désaturation progressive (sans effet)
var iron: StandardMaterial3D
var wax: ShaderMaterial
## Flammes des bougies : source de lumière, gardent leur couleur (pas du décor désaturé)
var flame: StandardMaterial3D


func _init() -> void:
	floor_mat = ShaderMaterial.new()
	floor_mat.shader = FLOOR_SHADER
	floor_mat.set_shader_parameter("albedo_tex", DALLES_ALBEDO)
	floor_mat.set_shader_parameter("normal_tex", DALLES_NORMAL)
	floor_mat.set_shader_parameter("rough_tex", DALLES_ROUGH)
	floor_mat.set_shader_parameter("macro_tex", MACRO)
	apply_floor_stone(floor_mat, GameData.get_domain("arena_layout").get("floor_stone", {}))
	stone_pale = stone(Color(0.86, 0.84, 0.82), 0.0)
	stone_mid = stone(Color(0.8, 0.79, 0.8), 0.0)
	stone_far = StandardMaterial3D.new()
	stone_far.albedo_color = Color(0.12, 0.122, 0.13)
	stone_far.roughness = 1.0
	var decor := GameData.get_domain("arena_layout").get("decor_colors", {}) as Dictionary
	# tissu vu des deux côtés, diffusion enveloppante (arena_decor_cloth.gdshader)
	cloth = flat(CLOTH_SHADER, Color(str(decor.get("cloth", CLOTH_FALLBACK))), 0.0, 0.95)
	bronze = flat(FLAT_SHADER, Color(0.32, 0.25, 0.17), 0.75, 0.5)
	iron = StandardMaterial3D.new()
	iron.albedo_color = Color(0.09, 0.09, 0.1)
	iron.metallic = 0.6
	iron.roughness = 0.6
	wax = flat(FLAT_SHADER, Color(0.75, 0.70, 0.6), 0.0, 0.7)
	wax.set_shader_parameter("emission", Color(1.0, 0.65, 0.35))
	wax.set_shader_parameter("emission_energy", 0.25)
	flame = StandardMaterial3D.new()
	flame.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	flame.albedo_color = Color(1.0, 0.78, 0.45)
	flame.emission_enabled = true
	flame.emission = Color(1.0, 0.62, 0.28)
	flame.emission_energy_multiplier = 4.0
	flame.billboard_mode = BaseMaterial3D.BILLBOARD_FIXED_Y
	flame.cull_mode = BaseMaterial3D.CULL_DISABLED


## Vrai matériau du sol (DA 2026-12-14) : remplace les dalles procédurales par une pierre scannée CC0
## (`arena_layout.json > floor_stone` : dossier `dir` de `assets/textures/pbr/`, `tile_m`, réglages du shader).
## Bloc absent, désactivé ou sans albédo : les dalles procédurales restent. Exemple :
##   apply_floor_stone(floor_mat, {"dir": "res://assets/textures/pbr/sol_dalles_cour/", "tile_m": 4.5})
static func apply_floor_stone(mat: ShaderMaterial, cfg: Dictionary) -> bool:
	if cfg.is_empty() or not bool(cfg.get("enabled", true)):
		return false
	var maps := PbrFloor.maps_in(str(cfg.get("dir", "")))
	if not maps.has("albedo"):
		return false
	for k: String in ["albedo", "normal", "rough", "ao", "height"]:
		if maps.has(k):
			mat.set_shader_parameter(k + "_tex", load(str(maps[k])))
	for k: String in ["tile_m", "stone_value", "ao_strength", "joint_level", "joint_dark", "joint_rough", "wear_level",
			"wear_polish", "normal_strength"]:
		if cfg.has(k):
			mat.set_shader_parameter(k, float(cfg[k]))
	return true


## Matériau uni du décor (`arena_decor_flat.gdshaderinc`) : couleur, métal, rugosité ; suit `decor_saturation`.
## Exemple : `flat(FLAT_SHADER, Color(0.32, 0.25, 0.17), 0.75, 0.5)` pour le bronze.
func flat(shader: Shader, albedo: Color, metallic: float, roughness: float) -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = shader
	m.set_shader_parameter("albedo", albedo)
	m.set_shader_parameter("metallic", metallic)
	m.set_shader_parameter("roughness", roughness)
	return m


## Pierre de taille triplanaire teintée ; `soot_base` = hauteur du sol au pied de l'élément.
func stone(tint: Color, soot_base: float) -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = STONE_SHADER
	m.set_shader_parameter("albedo_tex", PIERRE_ALBEDO)
	m.set_shader_parameter("normal_tex", PIERRE_NORMAL)
	m.set_shader_parameter("rough_tex", PIERRE_ROUGH)
	m.set_shader_parameter("macro_tex", MACRO)
	m.set_shader_parameter("tint", tint)
	m.set_shader_parameter("soot_base", soot_base)
	return m
