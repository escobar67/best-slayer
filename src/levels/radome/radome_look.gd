extends Node
## Lumière de jour de l'arène « Le Radôme 12 » (planche : ciel bleu nuageux, soleil haut, piste sombre et mate). Dans la
## scène de partie `radome_arena.tscn`, ce nœud remplace l'habillage de nuit de la Cour (`arena_look.gd`) : il pose son
## propre environnement et règle le soleil hérité. Éclairage provisoire du blocage (phase 1).

const SKY_SHADER := preload("res://assets/shaders/radome/radome_sky.gdshader")
const GameData := preload("res://src/core/game_data.gd")


func _ready() -> void:
	var arena := get_parent()
	var we := arena.get_node_or_null("WorldEnvironment") as WorldEnvironment
	var data: Dictionary = GameData.get_domain("arena_radome") if GameData.get_state() != GameData.State.NOT_LOADED else {}
	var detail: Dictionary = data.get("decor_detail", {})
	var detailed := bool(detail.get("enabled", false))
	if we != null:
		we.environment = day_environment(detailed)
	var sun := arena.get_node_or_null("Sun") as DirectionalLight3D
	if sun != null:
		# Décor détaillé : soleil plus bas venant de l'ouest (planche : dôme éclairé à gauche, ombres longues)
		var euler := Vector3(deg_to_rad(-32.0), deg_to_rad(-38.0), 0.0) if detailed else Vector3(deg_to_rad(-50.0), deg_to_rad(30.0), 0.0)
		sun.transform = Transform3D(Basis.from_euler(euler), Vector3(0, 20, 0))
		sun.light_color = Color(1.0, 0.93, 0.82) if detailed else Color(1.0, 0.96, 0.9)
		sun.light_energy = 1.45 if detailed else 1.0
		sun.shadow_enabled = true
		sun.shadow_opacity = 0.7
		sun.directional_shadow_max_distance = 90.0


## Ciel de jour, lumière ambiante du ciel, léger brouillard bleuté au loin.
static func day_environment(detailed := false) -> Environment:
	var sky := Sky.new()
	if detailed:
		var sm := ShaderMaterial.new()
		sm.shader = SKY_SHADER
		sky.sky_material = sm
	else:
		sky.sky_material = _procedural_sky()
	var env := _environment(sky)
	if detailed:
		env.ambient_light_energy = 0.38
		env.fog_density = 0.00035
		env.fog_sky_affect = 0.1
		env.tonemap_mode = Environment.TONE_MAPPER_AGX
		env.tonemap_exposure = 1.1
		env.adjustment_enabled = true
		env.adjustment_contrast = 1.08
		env.adjustment_saturation = 0.95
	return env


static func _procedural_sky() -> ProceduralSkyMaterial:
	var sky_mat := ProceduralSkyMaterial.new()
	sky_mat.sky_top_color = Color(0.28, 0.46, 0.74)
	sky_mat.sky_horizon_color = Color(0.66, 0.74, 0.84)
	sky_mat.sky_curve = 0.15
	sky_mat.ground_bottom_color = Color(0.2, 0.21, 0.2)
	sky_mat.ground_horizon_color = Color(0.6, 0.66, 0.72)
	return sky_mat


static func _environment(sky: Sky) -> Environment:
	var env := Environment.new()
	env.background_mode = Environment.BG_SKY
	env.sky = sky
	env.ambient_light_source = Environment.AMBIENT_SOURCE_SKY
	env.ambient_light_energy = 0.5
	env.reflected_light_source = Environment.REFLECTION_SOURCE_SKY
	env.tonemap_mode = Environment.TONE_MAPPER_ACES
	env.ssao_enabled = true
	env.glow_enabled = true
	env.glow_intensity = 0.4
	env.glow_bloom = 0.02
	env.fog_enabled = true
	env.fog_light_color = Color(0.66, 0.73, 0.82)
	env.fog_density = 0.0015 if sky.sky_material is ProceduralSkyMaterial else 0.0007
	env.fog_sky_affect = 0.3
	return env
