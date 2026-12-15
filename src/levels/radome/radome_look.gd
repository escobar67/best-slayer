extends Node
## Lumière de jour de l'arène « Le Radôme 12 » (planche : ciel bleu nuageux, soleil haut, piste sombre et mate). Dans la
## scène de partie `radome_arena.tscn`, ce nœud remplace l'habillage de nuit de la Cour (`arena_look.gd`) : il pose son
## propre environnement et règle le soleil hérité. Éclairage provisoire du blocage (phase 1).

const SKY_SHADER := preload("res://assets/shaders/radome/radome_sky.gdshader")
const GameData := preload("res://src/core/game_data.gd")
const ArenaGrade := preload("res://src/levels/arena/arena_grade.gd")
const ArenaProbe := preload("res://src/levels/arena/arena_probe.gd")
const ArenaAtmosphere := preload("res://src/levels/arena/arena_atmosphere.gd")

## Profil « AAA » lu au démarrage (vide sans le décor détaillé), environnement et soleil qu'il règle.
var _look: Dictionary = {}
var _we: WorldEnvironment
var _sun: DirectionalLight3D
## Contre-jour froid du rendu « AAA » (audit AAA 2026-12-09, constat 6) : directionnelle sans ombre, opposée au soleil
## (`look_aaa > rim_*`) ; absente sans `rim_energy`.
var _rim: DirectionalLight3D
## Sonde de reflets posée (`arena_maps.json > radome > reflection_probe`, audit du 2026-12-04 point 45 ; null en
## qualité basse ou sans données)
var probe: ReflectionProbe


func _ready() -> void:
	var arena := get_parent()
	var we := arena.get_node_or_null("WorldEnvironment") as WorldEnvironment
	var data: Dictionary = GameData.get_domain("arena_radome") if GameData.get_state() != GameData.State.NOT_LOADED else {}
	var detail: Dictionary = data.get("decor_detail", {})
	var detailed := bool(detail.get("enabled", false))
	var video: Dictionary = {}
	var settings := get_node_or_null("/root/Settings")
	if settings != null and settings.get("video") is Dictionary:
		video = settings.get("video")
	var look: Dictionary = data.get("look_aaa", {}) if detailed else {}
	if detailed and time_of_day(data) != "day":
		look = merged_look(look, data.get("look_" + time_of_day(data), {}) as Dictionary)
	if we != null:
		we.environment = day_environment(detailed)
		_apply_sky(we.environment, look.get("sky", {}) as Dictionary)
		if look.has("fog_light_color"):
			we.environment.fog_light_color = Color(str(look["fog_light_color"]))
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
		if not look.is_empty():
			# Ombres du rendu « AAA » (2026-11-27) : 4 cascades, longue portée pour le dôme, pénombre douce
			sun.directional_shadow_mode = DirectionalLight3D.SHADOW_PARALLEL_4_SPLITS
			sun.directional_shadow_max_distance = float(look.get("shadow_distance", 160.0))
			sun.shadow_opacity = float(look.get("shadow_opacity", 0.85))
			sun.light_volumetric_fog_energy = float(look.get("sun_fog_energy", 1.4))
			sun.light_energy = float(look.get("sun_energy", 1.6))
			var sc: Array = look.get("sun_color", [1.0, 0.92, 0.8])
			sun.light_color = Color(float(sc[0]), float(sc[1]), float(sc[2]))
			# Soleil bas et rasant (constat 6) : orientation du profil (tangage, lacet, roulis en degrés)
			var sr: Array = look.get("sun_rotation_deg", [])
			if sr.size() == 3:
				sun.basis = Basis.from_euler(Vector3(deg_to_rad(float(sr[0])), deg_to_rad(float(sr[1])), deg_to_rad(float(sr[2]))))
	if not look.is_empty() and float(look.get("rim_energy", 0.0)) > 0.0:
		_rim = DirectionalLight3D.new()
		_rim.name = "ContreJour"
		_rim.shadow_enabled = false
		_rim.sky_mode = DirectionalLight3D.SKY_MODE_LIGHT_ONLY   # le ciel garde la direction du soleil
		_rim.light_color = Color(str(look.get("rim_color", "#9DB8E8")))
		_rim.light_energy = float(look.get("rim_energy", 0.4))
		_rim.light_specular = float(look.get("rim_specular", 0.2))
		var rr: Array = look.get("rim_rotation_deg", [-25.0, 142.0, 0.0])
		_rim.rotation_degrees = Vector3(float(rr[0]), float(rr[1]), float(rr[2]))
		arena.add_child.call_deferred(_rim)
	_look = look
	_we = we
	_sun = sun
	apply_quality(video)
	# Étalonnage commun des arènes (audit visuel du 2026-12-03, axe 1) : le jour garde la palette cyan / or du jeu
	if we != null:
		ArenaGrade.apply(we.environment, grade_id())
	# Réglages vidéo changés en pleine partie (signalement du 2026-11-27) : appliqués tout de suite, plus seulement à la
	# partie suivante
	if settings != null and settings.has_signal("video_changed"):
		settings.connect("video_changed", _on_video_changed)


## Profil d'étalonnage du Radôme (`arena_radome.json > grade_profile`, « day » par défaut : jour céleste ; à une
## autre heure, `grade_profile_<heure>`, par exemple `grade_profile_dusk`).
func grade_id() -> String:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		return "day"
	var data := GameData.get_domain("arena_radome")
	var tod := time_of_day(data)
	if tod != "day":
		return str(data.get("grade_profile_" + tod, data.get("grade_profile", "day")))
	return str(data.get("grade_profile", "day"))


## Heure du Radôme (`arena_radome.json > time_of_day` : « day », « dusk » ou « night » ; « day » s'il manque). Fil
## « graphismes » du 2026-12-14 : Juan David a choisi le crépuscule doré. Exemple : `time_of_day({"time_of_day": "dusk"})` → "dusk".
static func time_of_day(data: Dictionary) -> String:
	var t := str(data.get("time_of_day", "day"))
	return t if t in ["day", "dusk", "night"] else "day"


## Profil « AAA » d'une autre heure : `look_aaa` recouvert clé par clé par `look_<heure>` (logique pure, copie).
## Exemple : `merged_look({"sun_energy": 1.85, "contrast": 1.1}, {"sun_energy": 0.5})` → {"sun_energy": 0.5, "contrast": 1.1}.
static func merged_look(base: Dictionary, over: Dictionary) -> Dictionary:
	var out := base.duplicate(true)
	for k: String in over:
		if not k.begins_with("_"):
			out[k] = over[k]
	return out


## Couleurs et astre du ciel peint (`look_* > sky` : zenith, horizon, ground, cloud_lit, cloud_shade, light_tint en
## « #RRGGBB » ; cloud_gain, coverage, sharpness, cirrus, rays, halo, disc_power, disc_gain, stars en nombres).
static func _apply_sky(env: Environment, sky: Dictionary) -> void:
	if env == null or env.sky == null or not (env.sky.sky_material is ShaderMaterial) or sky.is_empty():
		return
	var m := env.sky.sky_material as ShaderMaterial
	for k: String in sky:
		if k.begins_with("_"):
			continue
		var v: Variant = sky[k]
		m.set_shader_parameter(k, Color(str(v)) if v is String else float(v))


## Projecteurs du bord de piste (constat 6, `radome_decor.gd > _build_floodlights`) : couleur, portée et énergie de
## `look_aaa > accent_*` ; qualité basse : `accent_energy_low`.
func _set_accents(quality: int) -> void:
	var arena := get_parent()
	if arena == null or _look.is_empty():
		return
	var energy := float(_look.get("accent_energy", 2.0)) if quality >= 1 else float(_look.get("accent_energy_low", 1.0))
	for n in arena.find_children("Projecteur*", "OmniLight3D", true, false):
		var l := n as OmniLight3D
		l.light_color = Color(str(_look.get("accent_color", "#FFE6C2")))
		l.omni_range = float(_look.get("accent_range", 10.0))
		l.light_energy = energy


func _on_video_changed() -> void:
	var settings := get_node_or_null("/root/Settings")
	if settings != null and settings.get("video") is Dictionary:
		apply_quality(settings.get("video"))


## Ce qui dépend des options vidéo : effets d'écran de l'environnement et pénombre du soleil. Sans le profil « AAA »
## (décor détaillé coupé), seules les cases SSAO et lueur et la qualité s'appliquent (audit du 2026-12-04, point 67).
## Exemple : `look.apply_quality({"fx_quality": 0})` coupe SSR, SSIL, brouillard et SSAO.
func apply_quality(video: Dictionary) -> void:
	var quality := clampi(int(video.get("fx_quality", 2)), 0, 2)
	probe = ArenaProbe.sync(self, probe, ArenaProbe.config_for(get_parent(), "radome"), quality)
	if _look.is_empty():
		if _we != null and _we.environment != null:
			apply_toggles(_we.environment, video, quality)
		return
	if _we != null and _we.environment != null:
		apply_aaa(_we.environment, _look, quality, video)
		ArenaGrade.apply(_we.environment, grade_id())
	if _rim != null:
		_rim.visible = quality >= 1
	_set_accents(quality)
	# Poussière dorée dans la lumière rasante (passe « AAA » du 2026-12-14, `look_* > atmosphere`)
	var arena := get_parent() as Node3D
	if arena != null and arena.is_inside_tree():
		ArenaAtmosphere.build.call_deferred(arena, _look.get("atmosphere", []) as Array, quality >= 1)
	if _sun != null:
		# Pénombre douce : bruitée sans lissage temporel, donc coupée sans TAA (le grain du 2026-11-27)
		_sun.light_angular_distance = float(_look.get("sun_soft_deg", 0.0)) if quality >= 2 and bool(video.get("taa", true)) else 0.0


## Rendu « AAA » du Radôme (2026-11-27, arena_radome.json > look_aaa) selon la qualité des effets des options :
## haute = rebond de lumière (SSIL), reflets des flaques (SSR), brouillard volumétrique éclairé par le soleil (rayons),
## occlusion forte ; moyenne = occlusion et lueur seulement ; basse = rien de coûteux. SSAO et lueur suivent leurs cases.
static func apply_aaa(env: Environment, c: Dictionary, quality: int, video: Dictionary) -> void:
	var high := quality >= 2
	apply_toggles(env, video, quality)
	env.ssao_radius = float(c.get("ssao_radius", 1.6))
	env.ssao_intensity = float(c.get("ssao_intensity", 2.2))
	env.ssao_power = float(c.get("ssao_power", 1.6))
	env.ssao_detail = float(c.get("ssao_detail", 0.6))
	env.ssil_enabled = high and bool(c.get("ssil", true))
	env.ssil_radius = float(c.get("ssil_radius", 6.0))
	env.ssil_intensity = float(c.get("ssil_intensity", 0.8))
	env.ssr_enabled = high
	env.ssr_max_steps = int(c.get("ssr_steps", 64))
	env.ssr_fade_in = 0.15
	env.ssr_fade_out = 2.0
	env.ssr_depth_tolerance = 0.25
	env.volumetric_fog_enabled = high
	env.volumetric_fog_density = float(c.get("vol_fog_density", 0.004))
	var fa: Array = c.get("vol_fog_albedo", [0.85, 0.88, 0.95])
	env.volumetric_fog_albedo = Color(float(fa[0]), float(fa[1]), float(fa[2]))
	env.volumetric_fog_anisotropy = float(c.get("vol_fog_anisotropy", 0.7))
	env.volumetric_fog_length = float(c.get("vol_fog_length", 120.0))
	env.volumetric_fog_sky_affect = 0.0
	env.glow_intensity = float(c.get("glow_intensity", 0.35))
	env.glow_bloom = float(c.get("glow_bloom", 0.03))
	env.glow_hdr_threshold = float(c.get("glow_threshold", 1.1))
	env.adjustment_contrast = float(c.get("contrast", 1.12))
	env.adjustment_saturation = float(c.get("saturation", 0.98))
	env.ambient_light_energy = float(c.get("ambient_energy", 0.32))
	env.ambient_light_sky_contribution = float(c.get("ambient_sky", 0.85))
	# Brouillard de hauteur toujours actif, toutes qualités (constat 6) : brume basse sur la toundra
	if c.has("fog_height_density"):
		env.fog_enabled = true
		env.fog_height = float(c.get("fog_height", 0.0))
		env.fog_height_density = float(c["fog_height_density"])


## Cases SSAO et lueur des options vidéo, communes aux deux habillages du Radôme (avec ou sans décor détaillé) ;
## SSAO coupé aussi en qualité basse. Exemple : `apply_toggles(env, {"glow": false}, 2)` coupe la lueur.
static func apply_toggles(env: Environment, video: Dictionary, quality: int) -> void:
	env.ssao_enabled = bool(video.get("ssao", true)) and quality >= 1
	env.glow_enabled = bool(video.get("glow", true))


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
	# Tonemapper commun des arènes (audit du 2026-12-04, point 46) : arena_grade.json > tonemap
	ArenaGrade.apply_tonemap(env)
	env.ssao_enabled = true
	env.glow_enabled = true
	env.glow_intensity = 0.4
	env.glow_bloom = 0.02
	env.fog_enabled = true
	env.fog_light_color = Color(0.66, 0.73, 0.82)
	env.fog_density = 0.0015 if sky.sky_material is ProceduralSkyMaterial else 0.0007
	env.fog_sky_affect = 0.3
	return env
