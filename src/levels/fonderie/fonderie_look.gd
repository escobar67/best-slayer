extends "res://src/levels/arena/arena_look.gd"
## Lumière de « La Fonderie » (moodboard `arene-industrielle.png` : ciel couvert gris-bleu, lumière froide et diffuse,
## brume légère, néons blancs dans les alcôves). Dans la scène de partie `fonderie_arena.tscn`, ce nœud remplace
## l'habillage de la Cour : il pose son propre environnement couvert et règle le soleil hérité, puis passe par le
## pipeline de rendu commun des arènes (audit du 2026-12-04, point 13) : rendu « classique » / « peint » et qualité des
## effets des options vidéo (SSR, SSIL, brouillard volumétrique, contre-jour, lumière du héros, vignette), étalonnage
## `ArenaGrade`, désaturation progressive du décor et mutateur « Nuit Néon ». Tout cela vient de `arena_look.gd` ;
## seuls l'environnement, le soleil et les réglages du rendu peint (`arena_fonderie.json > lighting_peint`) changent.
## Sonde de reflets de la carte (`arena_maps.json > fonderie > reflection_probe`, audit du 2026-12-04 point 45),
## posée par `arena_look.gd > apply_look` selon la qualité des effets.


func _ready() -> void:
	var arena := get_parent()
	_waves = arena.get_node_or_null("WaveManager")
	day = is_day_map(arena)
	_sat_ramp = ArenaGrade.desaturation()
	_sat_profile = ArenaGrade.profile(_grade_id())
	var we := arena.get_node_or_null("WorldEnvironment") as WorldEnvironment
	if we != null:
		_env = overcast_environment()
		we.environment = _env
	_sun = arena.get_node_or_null("Sun") as DirectionalLight3D
	if _sun != null:
		_sun.transform = Transform3D(Basis.from_euler(Vector3(deg_to_rad(-40.0), deg_to_rad(35.0), 0.0)), Vector3(0, 14, 0))
		_sun.light_color = Color(0.82, 0.87, 0.95)
		_sun.light_energy = 0.6
		_sun.shadow_enabled = true
		_sun.shadow_opacity = 0.55
		_sun.directional_shadow_max_distance = 80.0
	# Pas de matériaux de la Cour (pierre, sol mouillé) ni de bougies : `_mats` reste nul, `_set_candles` ne trouve rien
	_snapshot_classic()
	_build_painted_nodes(arena)
	apply_look()
	var settings := get_node_or_null("/root/Settings")
	if settings != null and settings.has_signal("video_changed"):
		settings.connect("video_changed", apply_look)
	var night := preload("res://src/levels/arena/neon_night.gd").new()
	night.name = "NeonNight"
	add_child(night)


## Profil d'étalonnage de la Fonderie (`arena_fonderie.json > grade_profile`, « day » par défaut) : même courbe de
## couleur que les autres arènes, brume grise de ciel couvert au lieu du bleu céleste du profil de jour.
func _grade_id() -> String:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		return super()
	return str(GameData.get_domain("arena_fonderie").get("grade_profile", super()))


## Réglages du rendu « peint » de la Fonderie (`arena_fonderie.json > lighting_peint`, mêmes clés que la Cour).
func _painted_cfg() -> Dictionary:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		return {}
	return GameData.get_domain("arena_fonderie").get("lighting_peint", {})


## Couverture nuageuse de la Fonderie (`arena_fonderie.json > sky > cover`) : règle l'ombre de la lune (ciel couvert,
## pénombre plus large et ombre un peu plus claire, `ArenaLook.moon_shadow_for_cover`).
func _sky_cover() -> float:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		return -1.0
	return float((GameData.get_domain("arena_fonderie").get("sky", {}) as Dictionary).get("cover", -1.0))


## Carte de repli de la sonde de reflets (point 45) quand l'arène ne porte pas `map_id`.
func _probe_map_id() -> String:
	return "fonderie"


## Environnement couvert de la Fonderie (centre sombre et mat, bible d'art § 6 ; les télégraphes ressortent).
static func overcast_environment() -> Environment:
	var sky_mat := ProceduralSkyMaterial.new()
	sky_mat.sky_top_color = Color(0.2, 0.23, 0.29)
	sky_mat.sky_horizon_color = Color(0.42, 0.45, 0.51)
	sky_mat.sky_curve = 0.12
	sky_mat.ground_bottom_color = Color(0.09, 0.1, 0.11)
	sky_mat.ground_horizon_color = Color(0.38, 0.4, 0.45)
	var sky := Sky.new()
	sky.sky_material = sky_mat
	var clouds := cloud_sky_material()
	if clouds != null:
		sky.sky_material = clouds
		sky.process_mode = Sky.PROCESS_MODE_QUALITY   # ciel fixe : radiance calculée une fois
	var env := Environment.new()
	env.background_mode = Environment.BG_SKY
	env.sky = sky
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.56, 0.61, 0.7)
	env.ambient_light_energy = 0.6
	preload("res://src/levels/arena/arena_grade.gd").apply_tonemap(env)   # audit du 2026-12-04, point 46
	env.ssao_enabled = true
	env.glow_enabled = true
	env.glow_intensity = 0.6
	env.glow_bloom = 0.04
	env.fog_enabled = true
	env.fog_light_color = Color(0.32, 0.35, 0.4)
	env.fog_density = 0.009
	env.fog_sky_affect = 0.5
	env.adjustment_enabled = true
	env.adjustment_contrast = 1.05
	return env


## Ciel couvert nuageux (rendu AAA du 2026-12-07, `assets/shaders/fonderie_ciel.gdshader`) réglé par
## `arena_fonderie.json > sky` ; le halo suit le soleil du rendu peint (`lighting_peint > moon_rotation_deg`).
## Nul si les données ne sont pas chargées ou si `sky` est absent (repli : dégradé uni d'avant).
static func cloud_sky_material() -> ShaderMaterial:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		return null
	var data: Dictionary = GameData.get_domain("arena_fonderie")
	var cfg: Dictionary = data.get("sky", {})
	if cfg.is_empty():
		return null
	var mat := ShaderMaterial.new()
	mat.shader = preload("res://assets/shaders/fonderie_ciel.gdshader")
	for k: String in cfg:
		var v: Variant = cfg[k]
		mat.set_shader_parameter(k, Color(str(v)) if v is String else v)
	var rot: Array = (data.get("lighting_peint", {}) as Dictionary).get("moon_rotation_deg", [])
	if rot.size() == 3:
		var b := Basis.from_euler(Vector3(deg_to_rad(float(rot[0])), deg_to_rad(float(rot[1])), deg_to_rad(float(rot[2]))))
		mat.set_shader_parameter("sun_dir", b.z.normalized())   # la lumière éclaire vers -Z : le soleil est en +Z
	return mat


## Le décor de la Fonderie ne lit pas `decor_saturation` : son plafond de saturation reste sur l'Environment (point 14).
func _cap_on_environment() -> bool:
	return true


## Sonde de reflets selon la qualité des effets (point 45), sans repasser tout le rendu.
## Exemple : `look.apply_quality({"fx_quality": 0})` retire la sonde.
func apply_quality(video: Dictionary) -> void:
	probe = ArenaProbe.sync(self, probe, ArenaProbe.config_for(get_parent(), _probe_map_id()), clampi(int(video.get("fx_quality", 2)), 0, 2))
