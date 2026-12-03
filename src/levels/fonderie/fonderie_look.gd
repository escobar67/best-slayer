extends Node
## Lumière de « La Fonderie » (moodboard `arene-industrielle.png` : ciel couvert gris-bleu, lumière froide et diffuse,
## brume légère, néons blancs dans les alcôves). Dans la scène de partie `fonderie_arena.tscn`, ce nœud remplace
## l'habillage de nuit de la Cour (`arena_look.gd`) : il pose son propre environnement et règle le soleil hérité.
## Réglages repris de la scène de test validée (`fonderie_test.tscn`). Les cases SSAO et lueur des options vidéo
## sont suivies, aussi en pleine partie.

var _we: WorldEnvironment


func _ready() -> void:
	var arena := get_parent()
	_we = arena.get_node_or_null("WorldEnvironment") as WorldEnvironment
	if _we != null:
		_we.environment = overcast_environment()
	var sun := arena.get_node_or_null("Sun") as DirectionalLight3D
	if sun != null:
		sun.transform = Transform3D(Basis.from_euler(Vector3(deg_to_rad(-40.0), deg_to_rad(35.0), 0.0)), Vector3(0, 14, 0))
		sun.light_color = Color(0.82, 0.87, 0.95)
		sun.light_energy = 0.6
		sun.shadow_enabled = true
		sun.shadow_opacity = 0.55
		sun.directional_shadow_max_distance = 80.0
	var settings := get_node_or_null("/root/Settings")
	if settings != null and settings.get("video") is Dictionary:
		apply_quality(settings.get("video"))
	if settings != null and settings.has_signal("video_changed"):
		settings.connect("video_changed", _on_video_changed)


func _on_video_changed() -> void:
	var settings := get_node_or_null("/root/Settings")
	if settings != null and settings.get("video") is Dictionary:
		apply_quality(settings.get("video"))


## Cases SSAO et lueur des options vidéo. Exemple : `look.apply_quality({"ssao": false})` coupe l'occlusion.
func apply_quality(video: Dictionary) -> void:
	if _we == null or _we.environment == null:
		return
	_we.environment.ssao_enabled = bool(video.get("ssao", true))
	_we.environment.glow_enabled = bool(video.get("glow", true))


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
	var env := Environment.new()
	env.background_mode = Environment.BG_SKY
	env.sky = sky
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.56, 0.61, 0.7)
	env.ambient_light_energy = 0.6
	env.tonemap_mode = Environment.TONE_MAPPER_ACES
	env.tonemap_exposure = 0.95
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
