extends Node
## Habillage de l'arène « La Fonderie » (bible artistique §2, §6) — présentation seulement.
## Sol de dalles et grilles, remparts de pierre, lumière de forge chaude, ciel enfumé, obstacles en métal,
## et désaturation progressive du décor au fil de la partie pour faire ressortir les effets.

const Toon := preload("res://src/core/toon.gd")
const FLOOR_SHADER := preload("res://assets/shaders/fonderie_floor.gdshader")
const WALL_SHADER := preload("res://assets/shaders/fonderie_wall.gdshader")

## Saturation du décor : 1,0 au début, SAT_END à SAT_TIME secondes
const SAT_END := 0.72
const SAT_TIME := 1500.0

var _env: Environment
var _waves: Node


func _ready() -> void:
	var arena := get_parent()
	_waves = arena.get_node_or_null("WaveManager")
	_dress_environment(arena)
	_dress_floor(arena)
	_dress_walls(arena)
	_dress_obstacles(arena)
	_add_forge_lights(arena)


func _dress_environment(arena: Node) -> void:
	var we := arena.get_node_or_null("WorldEnvironment") as WorldEnvironment
	if we == null or we.environment == null:
		return
	_env = we.environment.duplicate() as Environment
	we.environment = _env
	var sky := ProceduralSkyMaterial.new()
	sky.sky_top_color = Color(0.10, 0.11, 0.18)
	sky.sky_horizon_color = Color(0.52, 0.36, 0.30)
	sky.ground_horizon_color = Color(0.30, 0.22, 0.20)
	sky.ground_bottom_color = Color(0.05, 0.05, 0.07)
	var s := Sky.new()
	s.sky_material = sky
	_env.sky = s
	_env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	_env.ambient_light_color = Color(0.42, 0.46, 0.60)
	_env.ambient_light_energy = 0.55
	_env.tonemap_mode = Environment.TONE_MAPPER_ACES
	_env.tonemap_exposure = 1.1
	_env.glow_enabled = true
	_env.glow_intensity = 0.7
	_env.glow_bloom = 0.05
	_env.fog_enabled = true
	_env.fog_light_color = Color(0.32, 0.27, 0.27)
	_env.fog_density = 0.008
	_env.fog_sky_affect = 0.4
	_env.adjustment_enabled = true
	_env.adjustment_saturation = 1.0
	_env.adjustment_contrast = 1.06
	var sun := arena.get_node_or_null("Sun") as DirectionalLight3D
	if sun:
		sun.light_color = Color(1.0, 0.86, 0.72)
		sun.light_energy = 1.15


func _dress_floor(arena: Node) -> void:
	var mi := arena.get_node_or_null("Floor/Mesh") as MeshInstance3D
	if mi:
		var m := ShaderMaterial.new()
		m.shader = FLOOR_SHADER
		mi.material_override = m


func _dress_walls(arena: Node) -> void:
	for n in ["WallN", "WallS", "WallE", "WallW"]:
		var mi := arena.get_node_or_null(n + "/Mesh") as MeshInstance3D
		if mi:
			var m := ShaderMaterial.new()
			m.shader = WALL_SHADER
			mi.material_override = m


func _dress_obstacles(arena: Node) -> void:
	var metal := StandardMaterial3D.new()
	metal.albedo_color = Color(0.14, 0.145, 0.16)
	metal.metallic = 0.35
	metal.roughness = 0.6
	Toon.stylize_material(metal, {"outline": 0.0, "rim": 0.3})
	for n in ["Block1", "Block2", "Block3", "Pillar", "Step"]:
		var mi := arena.get_node_or_null(n + "/Mesh") as MeshInstance3D
		if mi:
			mi.material_override = metal


## Feux de forge : lumières chaudes en bordure (pas de surface orange : couleur réservée au danger « feu »).
func _add_forge_lights(arena: Node) -> void:
	var spots := [Vector3(-26, 3.2, -26), Vector3(26, 3.2, -26), Vector3(-26, 3.2, 26), Vector3(26, 3.2, 26),
		Vector3(0, 3.2, -28), Vector3(0, 3.2, 28)]
	for p in spots:
		var l := OmniLight3D.new()
		l.position = p
		l.light_color = Color(1.0, 0.72, 0.45)
		l.light_energy = 2.2
		l.omni_range = 14.0
		l.shadow_enabled = false
		arena.add_child.call_deferred(l)


func _process(_delta: float) -> void:
	if _env == null or _waves == null:
		return
	var t := clampf(float(_waves.get("elapsed")) / SAT_TIME, 0.0, 1.0)
	_env.adjustment_saturation = lerpf(1.0, SAT_END, t)
