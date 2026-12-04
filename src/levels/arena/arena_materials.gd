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
const DALLES_ALBEDO := preload("res://assets/textures/arena/dalles_albedo.png")
const DALLES_NORMAL := preload("res://assets/textures/arena/dalles_normal.png")
const DALLES_ROUGH := preload("res://assets/textures/arena/dalles_rough.png")
const PIERRE_ALBEDO := preload("res://assets/textures/arena/pierre_albedo.png")
const PIERRE_NORMAL := preload("res://assets/textures/arena/pierre_normal.png")
const PIERRE_ROUGH := preload("res://assets/textures/arena/pierre_rough.png")
const MACRO := preload("res://assets/textures/arena/macro.png")

## Sol de dalles sombres (centre assombri)
var floor_mat: ShaderMaterial
## Pierre claire de la périphérie (arcades, colonnes, balustrades)
var stone_pale: ShaderMaterial
## Pierre des éléments du centre (estrades, socles, fûts) : plus sombre que la périphérie, plus claire que le sol
var stone_mid: ShaderMaterial
## Pierre lointaine (tours, îles) : sans détail fin
var stone_far: StandardMaterial3D
var cloth: StandardMaterial3D
var bronze: StandardMaterial3D
var iron: StandardMaterial3D
var wax: StandardMaterial3D
var flame: StandardMaterial3D


func _init() -> void:
	floor_mat = ShaderMaterial.new()
	floor_mat.shader = FLOOR_SHADER
	floor_mat.set_shader_parameter("albedo_tex", DALLES_ALBEDO)
	floor_mat.set_shader_parameter("normal_tex", DALLES_NORMAL)
	floor_mat.set_shader_parameter("rough_tex", DALLES_ROUGH)
	floor_mat.set_shader_parameter("macro_tex", MACRO)
	stone_pale = stone(Color(0.86, 0.84, 0.82), 0.0)
	stone_mid = stone(Color(0.8, 0.79, 0.8), 0.0)
	stone_far = StandardMaterial3D.new()
	stone_far.albedo_color = Color(0.12, 0.122, 0.13)
	stone_far.roughness = 1.0
	cloth = StandardMaterial3D.new()
	var decor := GameData.get_domain("arena_layout").get("decor_colors", {}) as Dictionary
	cloth.albedo_color = Color(str(decor.get("cloth", CLOTH_FALLBACK)))
	cloth.roughness = 0.95
	cloth.cull_mode = BaseMaterial3D.CULL_DISABLED
	cloth.diffuse_mode = BaseMaterial3D.DIFFUSE_LAMBERT_WRAP
	bronze = StandardMaterial3D.new()
	bronze.albedo_color = Color(0.32, 0.25, 0.17)
	bronze.metallic = 0.75
	bronze.roughness = 0.5
	iron = StandardMaterial3D.new()
	iron.albedo_color = Color(0.09, 0.09, 0.1)
	iron.metallic = 0.6
	iron.roughness = 0.6
	wax = StandardMaterial3D.new()
	wax.albedo_color = Color(0.75, 0.70, 0.6)
	wax.roughness = 0.7
	wax.emission_enabled = true
	wax.emission = Color(1.0, 0.65, 0.35)
	wax.emission_energy_multiplier = 0.25
	flame = StandardMaterial3D.new()
	flame.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	flame.albedo_color = Color(1.0, 0.78, 0.45)
	flame.emission_enabled = true
	flame.emission = Color(1.0, 0.62, 0.28)
	flame.emission_energy_multiplier = 4.0
	flame.billboard_mode = BaseMaterial3D.BILLBOARD_FIXED_Y
	flame.cull_mode = BaseMaterial3D.CULL_DISABLED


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
