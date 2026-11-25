extends Node
## Lumière de jour de l'arène « Le Radôme 12 » (planche : ciel bleu nuageux, soleil haut, piste sombre et mate). Dans la
## scène de partie `radome_arena.tscn`, ce nœud remplace l'habillage de nuit de la Cour (`arena_look.gd`) : il pose son
## propre environnement et règle le soleil hérité. Éclairage provisoire du blocage (phase 1).

func _ready() -> void:
	var arena := get_parent()
	var we := arena.get_node_or_null("WorldEnvironment") as WorldEnvironment
	if we != null:
		we.environment = day_environment()
	var sun := arena.get_node_or_null("Sun") as DirectionalLight3D
	if sun != null:
		sun.transform = Transform3D(Basis.from_euler(Vector3(deg_to_rad(-50.0), deg_to_rad(30.0), 0.0)), Vector3(0, 20, 0))
		sun.light_color = Color(1.0, 0.96, 0.9)
		sun.light_energy = 1.0
		sun.shadow_enabled = true
		sun.shadow_opacity = 0.7
		sun.directional_shadow_max_distance = 90.0


## Ciel de jour, lumière ambiante du ciel, léger brouillard bleuté au loin.
static func day_environment() -> Environment:
	var sky_mat := ProceduralSkyMaterial.new()
	sky_mat.sky_top_color = Color(0.28, 0.46, 0.74)
	sky_mat.sky_horizon_color = Color(0.66, 0.74, 0.84)
	sky_mat.sky_curve = 0.15
	sky_mat.ground_bottom_color = Color(0.2, 0.21, 0.2)
	sky_mat.ground_horizon_color = Color(0.6, 0.66, 0.72)
	var sky := Sky.new()
	sky.sky_material = sky_mat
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
	env.fog_density = 0.0015
	env.fog_sky_affect = 0.3
	return env
