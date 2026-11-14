extends Node
## Habillage de l'arène « Cour des Astres Morts » (chantier « vraie arène » du 2026-11-14 ; bible artistique §2, §6)
## — présentation seulement. Référence : `design/art/PNG/Image ChatGPT 11 nov. 2026, 17_21_47.png`.
## Nuit froide (ciel d'ardoise, clair de lune bleuté, brume de profondeur et brouillard bas dans le vide), bougies
## chaudes en périphérie, décor gothique (ArenaCour) ; le relief et le sol viennent du nœud Terrain.
## Désaturation progressive du décor au fil de la partie pour faire ressortir les effets.

const SKY_SHADER := preload("res://assets/shaders/arena_ciel.gdshader")
const ArenaCour := preload("res://src/levels/arena/arena_cour.gd")
const ArenaMaterials := preload("res://src/levels/arena/arena_materials.gd")

## Énergie de la lumière ambiante de nuit (sans mutateur) : les zones à l'ombre de la lune restent lisibles
const AMBIENT_ENERGY := 0.55

## Saturation du décor : 1,0 au début, SAT_END à SAT_TIME secondes
const SAT_END := 0.72
const SAT_TIME := 1500.0

var _env: Environment
var _waves: Node


func _ready() -> void:
	var arena := get_parent()
	_waves = arena.get_node_or_null("WaveManager")
	_dress_environment(arena)
	_dress_walls(arena)
	var terrain := arena.get_node_or_null("Terrain")
	var mats: ArenaMaterials = terrain.get("materials") if terrain != null else null
	var cour := ArenaCour.new()
	cour.name = "Cour"
	cour.build(mats)
	arena.add_child.call_deferred(cour)
	# Mutateur « Nuit Néon » : assombrit l'ambiance quand le crochet est actif (GDD Mutateurs de partie)
	var night := preload("res://src/levels/arena/neon_night.gd").new()
	night.name = "NeonNight"
	add_child(night)


func _dress_environment(arena: Node) -> void:
	var we := arena.get_node_or_null("WorldEnvironment") as WorldEnvironment
	if we == null or we.environment == null:
		return
	_env = we.environment.duplicate() as Environment
	we.environment = _env
	var sky_mat := ShaderMaterial.new()
	sky_mat.shader = SKY_SHADER
	var s := Sky.new()
	s.sky_material = sky_mat
	s.process_mode = Sky.PROCESS_MODE_QUALITY
	_env.sky = s
	_env.background_mode = Environment.BG_SKY
	_env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	_env.ambient_light_color = Color(0.5, 0.51, 0.57)
	_env.ambient_light_energy = AMBIENT_ENERGY
	_env.reflected_light_source = Environment.REFLECTION_SOURCE_SKY
	_env.tonemap_mode = Environment.TONE_MAPPER_ACES
	_env.tonemap_exposure = 1.05
	_env.glow_enabled = true
	_env.glow_intensity = 0.55
	_env.glow_bloom = 0.0
	_env.glow_hdr_threshold = 1.1
	_env.fog_enabled = true
	_env.fog_light_color = Color(0.19, 0.2, 0.24)
	_env.fog_light_energy = 1.0
	_env.fog_density = 0.0065
	_env.fog_sky_affect = 0.35
	_env.fog_aerial_perspective = 0.4
	# brouillard bas : remplit le vide sous la cour (falaise nord), sans voiler l'aire de jeu
	_env.fog_height = -1.5
	_env.fog_height_density = 0.12
	_env.ssao_enabled = true
	_env.ssao_intensity = 1.6
	_env.adjustment_enabled = true
	_env.adjustment_saturation = 1.0
	_env.adjustment_contrast = 1.06
	var sun := arena.get_node_or_null("Sun") as DirectionalLight3D
	if sun:
		# clair de lune froid venu du sud-est (côté caméra au départ) : héros et ennemis éclairés de face, ombres vers le nord
		sun.light_color = Color(0.8, 0.83, 0.92)
		sun.light_energy = 1.0
		sun.shadow_enabled = true
		sun.rotation_degrees = Vector3(-60.0, 25.0, 0.0)
		sun.directional_shadow_max_distance = 70.0


func _dress_walls(arena: Node) -> void:
	for n in ["WallN", "WallS", "WallE", "WallW"]:
		var mi := arena.get_node_or_null(n + "/Mesh") as MeshInstance3D
		if mi:
			mi.visible = false   # collision gardée ; le décor (galeries, balustrade) vient d'ArenaCour


func _process(_delta: float) -> void:
	if _env == null or _waves == null:
		return
	var t := clampf(float(_waves.get("elapsed")) / SAT_TIME, 0.0, 1.0)
	_env.adjustment_saturation = lerpf(1.0, SAT_END, t)
