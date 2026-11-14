extends Node
## Habillage de l'arène « La Fonderie » (bible artistique §2, §6) — présentation seulement.
## D'après le moodboard « Arène industrielle » : cour de dalles gris-bleu et grilles, arcades gothiques
## (ArenaSet), ciel couvert froid, néons, plateformes octogonales cerclées de rouille, et désaturation
## progressive du décor au fil de la partie pour faire ressortir les effets.

const Toon := preload("res://src/core/toon.gd")
const FLOOR_SHADER := preload("res://assets/shaders/fonderie_floor.gdshader")
const ArenaSet := preload("res://src/levels/arena/arena_set.gd")
const ArenaBuilder := preload("res://src/levels/arena/arena_builder.gd")
const GameData := preload("res://src/core/game_data.gd")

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
	# Arène générée (GDD Arène procédurale) : le serveur a tiré le plan ; on l'instancie avec le décor de son univers
	var server := arena.get_node_or_null("MatchServer")
	var layout: Variant = server.get("arena_layout") if server != null else null
	if layout != null:
		var theme := ArenaBuilder.theme_for(layout)
		ArenaBuilder.build(arena, layout, GameData.get_domain("arena_gen"), theme)
		theme.apply_environment(_env, arena.get_node_or_null("Sun") as DirectionalLight3D)
		var floor_mesh := arena.get_node_or_null("Floor/Mesh") as MeshInstance3D
		if floor_mesh:
			floor_mesh.material_override = theme.floor_material()
	else:
		_dress_floor(arena)
		_dress_obstacles(arena)
		ArenaSet.new().build(arena)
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
	var sky := ProceduralSkyMaterial.new()
	sky.sky_top_color = Color(0.22, 0.25, 0.30)
	sky.sky_horizon_color = Color(0.44, 0.47, 0.52)
	sky.ground_horizon_color = Color(0.40, 0.42, 0.46)
	sky.ground_bottom_color = Color(0.10, 0.11, 0.12)
	sky.sky_curve = 0.12
	var s := Sky.new()
	s.sky_material = sky
	_env.sky = s
	_env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	_env.ambient_light_color = Color(0.58, 0.63, 0.72)
	_env.ambient_light_energy = 0.45
	_env.tonemap_mode = Environment.TONE_MAPPER_ACES
	_env.tonemap_exposure = 0.95
	_env.glow_enabled = true
	_env.glow_intensity = 0.6
	_env.glow_bloom = 0.04
	_env.fog_enabled = true
	_env.fog_light_color = Color(0.33, 0.36, 0.41)
	_env.fog_density = 0.008
	_env.fog_sky_affect = 0.5
	_env.adjustment_enabled = true
	_env.adjustment_saturation = 1.0
	_env.adjustment_contrast = 1.05
	var sun := arena.get_node_or_null("Sun") as DirectionalLight3D
	if sun:
		sun.light_color = Color(0.82, 0.87, 0.95)   # jour couvert : lumière froide et diffuse
		sun.light_energy = 0.75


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
			mi.visible = false   # collision gardée ; le décor (arcades, muret) vient d'ArenaSet


## Plateformes octogonales (pierre cerclée de rouille, moodboard) ; presse et socle en métal.
func _dress_obstacles(arena: Node) -> void:
	var stone := StandardMaterial3D.new()
	stone.albedo_color = Color(0.21, 0.22, 0.24)
	stone.roughness = 0.95
	Toon.stylize_material(stone, {"outline": 0.02, "rim": 0.2})
	var rust := StandardMaterial3D.new()
	rust.albedo_color = Color(0.36, 0.2, 0.13)
	rust.metallic = 0.55
	rust.roughness = 0.7
	Toon.stylize_material(rust, {"outline": 0.0, "rim": 0.2})
	var metal := StandardMaterial3D.new()
	metal.albedo_color = Color(0.2, 0.21, 0.23)
	metal.metallic = 0.5
	metal.roughness = 0.6
	Toon.stylize_material(metal, {"outline": 0.02, "rim": 0.3})
	for n in ["Block1", "Block3"]:
		var mi := arena.get_node_or_null(n + "/Mesh") as MeshInstance3D
		if mi == null:
			continue
		mi.material_override = stone
		var cm := mi.mesh as CylinderMesh
		if cm == null:
			continue
		# 8 équerres rouillées sur le pourtour
		for k in 8:
			var a := TAU * (k + 0.5) / 8.0
			var b := MeshInstance3D.new()
			var bm := BoxMesh.new()
			bm.size = Vector3(0.55, cm.height + 0.06, 0.18)
			b.mesh = bm
			b.material_override = rust
			mi.add_child(b)
			b.position = Vector3(sin(a), 0.0, cos(a)) * (cm.bottom_radius * 0.93)
			b.rotation.y = a
		# marche basse autour
		var step := MeshInstance3D.new()
		var sm := CylinderMesh.new()
		sm.top_radius = cm.bottom_radius + 0.35
		sm.bottom_radius = cm.bottom_radius + 0.4
		sm.height = 0.18
		sm.radial_segments = 8
		step.mesh = sm
		step.material_override = stone
		mi.add_child(step)
		step.position.y = -cm.height * 0.5 + 0.09
	for n in ["Block2", "Pillar", "Step"]:
		var mi := arena.get_node_or_null(n + "/Mesh") as MeshInstance3D
		if mi:
			mi.material_override = metal


func _process(_delta: float) -> void:
	if _env == null or _waves == null:
		return
	var t := clampf(float(_waves.get("elapsed")) / SAT_TIME, 0.0, 1.0)
	_env.adjustment_saturation = lerpf(1.0, SAT_END, t)
