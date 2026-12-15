extends Node
## Habillage de l'arène « Cour des Astres Morts » (chantier « vraie arène » du 2026-11-14 ; bible artistique §2, §6)
## — présentation seulement. Référence : `design/art/PNG/Image ChatGPT 11 nov. 2026, 17_21_47.png`.
## Nuit froide (ciel d'ardoise, clair de lune bleuté, brume de profondeur et brouillard bas dans le vide), bougies
## chaudes en périphérie, décor gothique (ArenaCour) ; le relief et le sol viennent du nœud Terrain.
## Désaturation progressive du décor au fil de la partie pour faire ressortir les effets.
## Carte « cour_jour » (moment de la journée de la carte, `arena_maps.json > time`, 2026-12-02) : la même Cour en plein
## jour — ciel de cumulus, soleil chaud, sol sec (`arena_layout.json > lighting_jour`, `lighting_peint_jour`).

const SKY_SHADER := preload("res://assets/shaders/arena_ciel.gdshader")
## Ciel de jour : les cumulus du Radôme, recolorés par `lighting_jour > sky`
const DAY_SKY_SHADER := preload("res://assets/shaders/radome/radome_sky.gdshader")
const MapCatalog := preload("res://src/core/map_catalog.gd")
const ArenaAtmosphere := preload("res://src/levels/arena/arena_atmosphere.gd")
const ArenaCour := preload("res://src/levels/arena/arena_cour.gd")
const ArenaMaterials := preload("res://src/levels/arena/arena_materials.gd")
const GameData := preload("res://src/core/game_data.gd")
## Finition de l'image (netteté, aberration, grain, vignette ; rendu AAA du 2026-12-06), sous l'interface
const VIGNETTE_SHADER := preload("res://assets/shaders/post_finish.gdshader")
const ArenaGrade := preload("res://src/levels/arena/arena_grade.gd")
const FloorWetMask := preload("res://src/levels/arena/floor_wet_mask.gd")
const ArenaProbe := preload("res://src/levels/arena/arena_probe.gd")

## Énergie de la lumière ambiante de nuit (sans mutateur) : les zones à l'ombre de la lune restent lisibles
const AMBIENT_ENERGY := 0.55

## Désaturation progressive : rampe `arena_grade.json > decor_desaturation`, bornée par le `saturation_cap` du profil
## d'étalonnage (relevés une fois dans `_ready`, lus à chaque image par `_process`). Posée sur les matériaux du décor
## (paramètre global `decor_saturation`), jamais sur l'Environment : effets, télégraphes, ennemis, héros et HUD
## gardent leur saturation (audit du 2026-12-04, point 14).
var _sat_ramp := {}
var _sat_profile := {}
## Dernière saturation du décor envoyée au rendu (-1 : aucune) : n'écrit le paramètre global que s'il change
var _decor_sat := -1.0

var _env: Environment
var _waves: Node
var _sun: DirectionalLight3D
var _mats: ArenaMaterials
## Contre-jour du rendu « peint » : suit la caméra pour dessiner un liseré chaud sur les silhouettes
var _rim: DirectionalLight3D
## Lumière d'appoint froide du rendu « peint » (2026-12-05, éclairage chaud / froid) : directionnelle sans ombre, à
## l'opposé de la lumière principale ; absente (invisible) si le profil ne donne pas `fill_energy`
var _fill: DirectionalLight3D
var _vignette: CanvasLayer
## Lumière douce qui accompagne le héros local (rendu « peint », qualité moyenne et plus)
var _hero_light: OmniLight3D
var _hero_offset := Vector3(0.0, 3.2, 1.6)
var _hero: Node3D
## Valeurs du rendu « classique » relevées après l'habillage d'origine (pour revenir en arrière en jeu)
var _classic := {}
## Réglages déjà appliqués (rendu, qualité, SSAO, glow) : évite de réécrire l'éclairage à chaque réglage vidéo
var _applied_key := ""
## Bougies de la périphérie (lumières de ArenaCour) et leur énergie d'origine
var _candles: Array[OmniLight3D] = []
var _candle_energy := 1.6
## Délai avant de rechercher à nouveau le héros local s'il n'existe pas encore
var _hero_retry := 0.0
## Rendu appliqué : 0 classique, 1 peint
var look := 0
## Qualité des effets appliquée : 0 bas, 1 moyen, 2 haut
var quality := 2
## Cour en plein jour (carte dont `time` vaut « day ») : éclairage `lighting_jour` / `lighting_peint_jour`
var day := false
## Sonde de reflets de la carte (`arena_maps.json > maps.<carte>.reflection_probe`, audit du 2026-12-04 point 45) ;
## null en qualité basse ou sans données. Sa capture unique se fait au premier rendu, Cour déjà posée (ajout différé).
var probe: ReflectionProbe


func _ready() -> void:
	var arena := get_parent()
	_waves = arena.get_node_or_null("WaveManager")
	day = is_day_map(arena)
	_sat_ramp = ArenaGrade.desaturation()
	_sat_profile = ArenaGrade.profile(_grade_id())
	_update_decor_saturation(0.0)
	_dress_environment(arena)
	if day:
		_dress_day(arena, GameData.get_domain("arena_layout").get("lighting_jour", {}))
	_dress_walls(arena)
	var terrain := arena.get_node_or_null("Terrain")
	var mats: ArenaMaterials = terrain.get("materials") if terrain != null else null
	_mats = mats
	# Sol mat au centre, humide en périphérie seulement, pour tous les rendus (audit du 2026-12-04, point 15)
	if _mats != null:
		FloorWetMask.apply(_mats.floor_mat, GameData.get_domain("arena_layout").get("floor_wet_mask", {}))
	_sun = arena.get_node_or_null("Sun") as DirectionalLight3D
	_snapshot_classic()
	_build_painted_nodes(arena)
	apply_look()
	var settings := get_node_or_null("/root/Settings")
	if settings != null and settings.has_signal("video_changed"):
		settings.connect("video_changed", apply_look)
	var cour := ArenaCour.new()
	cour.name = "Cour"
	cour.build(mats)
	arena.add_child.call_deferred(cour)
	# Bougies et braseros n'existent qu'une fois la Cour ajoutée (ajout différé) : appel différé APRÈS cet ajout
	# (avant le 2026-12-09, il passait avant et ne trouvait aucune lumière : énergies du profil jamais posées)
	_refresh_candles.call_deferred()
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
	# Tonemapper commun des arènes (audit du 2026-12-04, point 46) : arena_grade.json > tonemap
	ArenaGrade.apply_tonemap(_env)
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


## Vrai si la scène de l'arène est une carte de jour (métadonnée `map_id` de la racine, « cour » sinon ;
## `arena_maps.json > time`). Exemple : la racine de `arena_jour.tscn` déclare « cour_jour » → vrai.
static func is_day_map(arena: Node) -> bool:
	if arena == null or GameData.get_state() == GameData.State.NOT_LOADED:
		return false
	var id := str(arena.get_meta(&"map_id", "cour"))
	return MapCatalog.time_of_day(GameData.get_domain("arena_maps"), id) == "day"


## Profil d'étalonnage commun (`arena_grade.json > profiles`) : celui du moment de la journée de la carte. Les arènes
## qui héritent de cet habillage (la Fonderie) peuvent nommer le leur.
## Carte de repli de la sonde de reflets quand l'arène ne porte pas `map_id` (point 45). Les sous-classes la changent.
func _probe_map_id() -> String:
	return "cour_jour" if day else "cour"


## Vrai : le plafond de saturation du profil est posé sur l'Environment. La Cour le porte sur ses matériaux de décor
## (`decor_saturation`, point 14) et renvoie faux ; une arène dont le décor ne lit pas ce paramètre (Fonderie) le garde.
func _cap_on_environment() -> bool:
	return false


func _grade_id() -> String:
	return "day" if day else "night"


## Réglages du rendu « peint » selon le moment de la journée de la carte.
func _painted_cfg() -> Dictionary:
	return GameData.get_domain("arena_layout").get("lighting_peint_jour" if day else "lighting_peint", {})


## Couverture nuageuse du ciel (0 ciel clair, 1 couvert) qui règle l'ombre de la lune ou du soleil ; -1 : pas de
## règle, l'ombre suit `moon_soft_deg`, `moon_shadow_blur`, `moon_shadow_opacity` du profil. Cour de jour :
## `lighting_peint_jour > sky > coverage`.
func _sky_cover() -> float:
	var sky: Variant = _painted_cfg().get("sky", {})
	if sky is Dictionary and (sky as Dictionary).has("coverage"):
		return float((sky as Dictionary)["coverage"])
	return -1.0


## Ombre portée selon la couverture nuageuse (2026-12-14) : ciel clair (≤ 0,3) = astre de 0,5° (pénombre fine, ombre
## dense) ; couvert (≥ 0,9) = 2° de pénombre, bord un peu flou, ombre plus claire. Logique pure.
## Exemple : `moon_shadow_for_cover(0.8)` → {"moon_soft_deg": 1.75, "moon_shadow_blur": 1.22, "moon_shadow_opacity": 0.75}.
static func moon_shadow_for_cover(cover: float) -> Dictionary:
	var t := clampf((cover - 0.3) / 0.6, 0.0, 1.0)
	return {"moon_soft_deg": lerpf(0.5, 2.0, t), "moon_shadow_blur": lerpf(0.8, 1.3, t),
		"moon_shadow_opacity": lerpf(0.92, 0.72, t)}


## Plein jour, par-dessus l'habillage de nuit : ciel de cumulus, lumière ambiante lavande, brouillard clair, soleil
## chaud. Base des deux rendus (le rendu « Classique » s'arrête là, le « peint » ajoute `lighting_peint_jour`).
func _dress_day(arena: Node, c: Dictionary) -> void:
	if _env != null:
		var sm := ShaderMaterial.new()
		sm.shader = DAY_SKY_SHADER
		var sky_cfg: Dictionary = c.get("sky", {})
		for k: String in sky_cfg:
			var v: Variant = sky_cfg[k]
			sm.set_shader_parameter(k, Color(str(v)) if v is String else v)
		_env.sky.sky_material = sm
		_env.ambient_light_color = Color(str(c.get("ambient_color", "#9EA5C2")))
		_env.ambient_light_energy = float(c.get("ambient_energy", 0.7))
		_env.fog_light_color = Color(str(c.get("fog_color", "#A9B2CC")))
		_env.fog_density = float(c.get("fog_density", 0.003))
		_env.fog_sky_affect = float(c.get("fog_sky_affect", 0.2))
		_env.fog_height_density = float(c.get("fog_height_density", 0.05))
	var sun := arena.get_node_or_null("Sun") as DirectionalLight3D
	if sun != null:
		sun.light_color = Color(str(c.get("sun_color", "#FFE8C8")))
		sun.light_energy = float(c.get("sun_energy", 1.6))
		var r: Array = c.get("sun_rotation_deg", [-48.0, 25.0, 0.0])
		if r.size() == 3:
			sun.rotation_degrees = Vector3(float(r[0]), float(r[1]), float(r[2]))


func _dress_walls(arena: Node) -> void:
	for n in ["WallN", "WallS", "WallE", "WallW"]:
		var mi := arena.get_node_or_null(n + "/Mesh") as MeshInstance3D
		if mi:
			mi.visible = false   # collision gardée ; le décor (galeries, balustrade) vient d'ArenaCour


func _process(_delta: float) -> void:
	_follow_camera()
	if _waves == null:
		return
	_update_decor_saturation(float(_waves.get("elapsed")))


## Saturation du décor à `elapsed` secondes : rampe bornée par le plafond (`ArenaGrade.saturation_at`), posée sur le
## paramètre global `decor_saturation` seulement quand elle change (audit du 2026-12-04, point 14).
func _update_decor_saturation(elapsed: float) -> void:
	var sat := ArenaGrade.saturation_at(elapsed, _sat_ramp, _sat_profile)
	if absf(sat - _decor_sat) < 0.0005:
		return
	_decor_sat = sat
	ArenaGrade.set_decor_saturation(sat)


## Le paramètre global survit à la scène : le hub et les autres arènes (mêmes matériaux de pierre) repartent en
## pleine couleur.
func _exit_tree() -> void:
	ArenaGrade.set_decor_saturation(1.0)
	_decor_sat = -1.0


# --- Rendu « peint » (graphismes du 2026-11-22) ----------------------------------------------------------------------
# Réglages : arena_layout.json > lighting_peint. Réglages vidéo : « Rendu » (classique / peint) et « Qualité des
# effets » (bas / moyen / haut). Le rendu classique garde exactement les valeurs d'avant pour comparer.

func _snapshot_classic() -> void:
	if _env == null:
		return
	_classic = {"ambient_color": _env.ambient_light_color, "ambient_energy": _env.ambient_light_energy,
		"glow_intensity": _env.glow_intensity, "glow_bloom": _env.glow_bloom, "glow_threshold": _env.glow_hdr_threshold,
		"ssao_intensity": _env.ssao_intensity, "ssao_radius": _env.ssao_radius, "contrast": _env.adjustment_contrast,
		"brightness": _env.adjustment_brightness}
	if _sun != null:
		_classic["moon_color"] = _sun.light_color
		_classic["moon_energy"] = _sun.light_energy
		_classic["moon_soft"] = _sun.light_angular_distance
		_classic["moon_blur"] = _sun.shadow_blur
		_classic["moon_shadow_opacity"] = _sun.shadow_opacity
		_classic["moon_shadow_distance"] = _sun.directional_shadow_max_distance
		_classic["moon_basis"] = _sun.basis
		_classic["moon_fog_energy"] = _sun.light_volumetric_fog_energy
	_classic["fog_density"] = _env.fog_density
	if _mats != null:
		_classic["stone_pale_tint"] = _mats.stone_pale.get_shader_parameter("tint")
		_classic["stone_mid_tint"] = _mats.stone_mid.get_shader_parameter("tint")
		var ft: Variant = _mats.floor_mat.get_shader_parameter("tint")
		_classic["floor_tint"] = ft if ft != null else Vector3.ONE
		var fw: Variant = _mats.floor_mat.get_shader_parameter("wet_amount")
		_classic["floor_wet"] = fw if fw != null else 0.55


func _build_painted_nodes(arena: Node) -> void:
	_rim = DirectionalLight3D.new()
	_rim.name = "ContreJour"
	_rim.shadow_enabled = false
	# Pas de reflet spéculaire : venu face à la caméra, il ferait une grande tache blanche sur le sol mouillé
	_rim.light_specular = 0.0
	# Invisible pour le ciel : le ciel de jour prend la direction du soleil (LIGHT0), pas celle du contre-jour
	_rim.sky_mode = DirectionalLight3D.SKY_MODE_LIGHT_ONLY
	_rim.visible = false
	arena.add_child.call_deferred(_rim)
	_fill = DirectionalLight3D.new()
	_fill.name = "Appoint"
	_fill.shadow_enabled = false
	_fill.light_specular = 0.15
	_fill.sky_mode = DirectionalLight3D.SKY_MODE_LIGHT_ONLY
	_fill.visible = false
	arena.add_child.call_deferred(_fill)
	_hero_light = OmniLight3D.new()
	_hero_light.name = "LumiereHeros"
	_hero_light.shadow_enabled = false
	_hero_light.light_specular = 0.25
	_hero_light.omni_attenuation = 1.2
	_hero_light.visible = false
	arena.add_child.call_deferred(_hero_light)
	_vignette = CanvasLayer.new()
	_vignette.name = "Vignette"
	_vignette.layer = -5   # au-dessus de la 3D, sous le HUD
	var rect := ColorRect.new()
	rect.set_anchors_preset(Control.PRESET_FULL_RECT)
	rect.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var mat := ShaderMaterial.new()
	mat.shader = VIGNETTE_SHADER
	rect.material = mat
	_vignette.add_child(rect)
	_vignette.visible = false
	add_child(_vignette)


## Applique le rendu choisi dans les options (« Rendu », « Qualité des effets ») ; rappelé à chaque changement des
## réglages vidéo, mais ne réécrit l'éclairage que si l'un de ces deux réglages (ou SSAO / glow) a changé. Si le
## mutateur « Nuit Néon » est actif, son assombrissement est retiré puis remis sur les nouvelles valeurs.
func apply_look() -> void:
	var video := _video()
	var key := "%d|%d|%s|%s" % [clampi(int(video.get("render_look", 1)), 0, 1), clampi(int(video.get("fx_quality", 2)), 0, 2),
		video.get("ssao", true), video.get("glow", true)]
	if key == _applied_key:
		return
	_applied_key = key
	look = clampi(int(video.get("render_look", 1)), 0, 1)
	quality = clampi(int(video.get("fx_quality", 2)), 0, 2)
	probe = ArenaProbe.sync(self, probe, ArenaProbe.config_for(get_parent(), _probe_map_id()), quality)
	if _env == null:
		return
	var night := get_node_or_null("NeonNight")
	var night_on := night != null and bool(night.get("active"))
	if night_on:
		night.call("_restore")
	if look == 0:
		_apply_classic(video)
	else:
		_apply_painted(_painted_cfg(), video)
	# Étalonnage commun des arènes (audit visuel du 2026-12-03) : même signature de couleur que le Radôme
	# Plafond de saturation porté par le décor (`_update_decor_saturation`), pas par l'Environment (point 14)
	# Ambiance commune (lueur, SSAO, SSIL, brouillard volumétrique : arena_grade.json > ambiance) en rendu peint seulement
	ArenaGrade.apply(_env, _grade_id(), _cap_on_environment(), look != 0)
	if night_on:
		night.call("_darken")


func _video() -> Dictionary:
	var settings := get_node_or_null("/root/Settings")
	var v: Variant = settings.get("video") if settings != null else null
	return v if v is Dictionary else {}


func _apply_classic(video: Dictionary) -> void:
	if _classic.is_empty():
		return
	_env.ambient_light_color = _classic["ambient_color"]
	_env.ambient_light_energy = _classic["ambient_energy"]
	_env.glow_intensity = _classic["glow_intensity"]
	_env.glow_bloom = _classic["glow_bloom"]
	_env.glow_hdr_threshold = _classic["glow_threshold"]
	_env.ssao_intensity = _classic["ssao_intensity"]
	_env.ssao_radius = _classic["ssao_radius"]
	_env.adjustment_contrast = _classic["contrast"]
	_env.adjustment_brightness = _classic["brightness"]
	# SSAO et glow suivent les options (avant le 2026-11-22, ces deux cases n'avaient aucun effet dans l'arène)
	_env.ssao_enabled = bool(video.get("ssao", true))
	_env.glow_enabled = bool(video.get("glow", true))
	_env.ssil_enabled = false
	_env.ssr_enabled = false
	_env.volumetric_fog_enabled = false
	_env.fog_density = _classic.get("fog_density", _env.fog_density)
	if _sun != null and _classic.has("moon_color"):
		_sun.light_color = _classic["moon_color"]
		_sun.light_energy = _classic["moon_energy"]
		_sun.light_angular_distance = _classic["moon_soft"]
		_sun.shadow_blur = _classic.get("moon_blur", 1.0)
		_sun.shadow_opacity = _classic.get("moon_shadow_opacity", _sun.shadow_opacity)
		_sun.directional_shadow_max_distance = _classic.get("moon_shadow_distance", _sun.directional_shadow_max_distance)
		_sun.basis = _classic["moon_basis"]
		_sun.light_volumetric_fog_energy = _classic["moon_fog_energy"]
	if _fill != null:
		_fill.visible = false
	if _mats != null and _classic.has("stone_pale_tint"):
		_mats.stone_pale.set_shader_parameter("tint", _classic["stone_pale_tint"])
		_mats.stone_mid.set_shader_parameter("tint", _classic["stone_mid_tint"])
		_mats.floor_mat.set_shader_parameter("tint", _classic["floor_tint"])
		_mats.floor_mat.set_shader_parameter("wet_amount", _classic["floor_wet"])
	_set_candles(_candle_energy)
	if _rim != null:
		_rim.visible = false
	if _hero_light != null:
		_hero_light.visible = false
	if _vignette != null:
		_vignette.visible = false


func _apply_painted(c: Dictionary, video: Dictionary) -> void:
	var high := quality >= 2
	_env.ambient_light_color = Color(str(c.get("ambient_color", "#5E6B85")))
	_env.ambient_light_energy = float(c.get("ambient_energy", 0.4))
	_env.glow_enabled = bool(video.get("glow", true))
	_env.glow_intensity = float(c.get("glow_intensity", 0.85))
	_env.glow_bloom = float(c.get("glow_bloom", 0.04))
	_env.glow_hdr_threshold = float(c.get("glow_threshold", 1.05))
	_env.ssao_enabled = bool(video.get("ssao", true))
	_env.ssao_intensity = float(c.get("ssao_intensity", 2.0))
	_env.ssao_radius = float(c.get("ssao_radius", 1.4))
	_env.adjustment_contrast = float(c.get("contrast", 1.12))
	_env.adjustment_brightness = float(c.get("brightness", 0.98))
	# Qualité haute : rebond de lumière (SSIL), reflets du sol mouillé (SSR), brouillard volumétrique
	_env.ssil_enabled = high
	_env.ssil_intensity = float(c.get("ssil_intensity", 0.9))
	_env.ssr_enabled = high
	_env.ssr_max_steps = int(c.get("ssr_steps", 48))
	_env.volumetric_fog_enabled = high
	_env.volumetric_fog_density = float(c.get("vol_fog_density", 0.014))
	_env.volumetric_fog_albedo = Color(str(c.get("vol_fog_albedo", "#8C9ABF")))
	_env.volumetric_fog_anisotropy = float(c.get("vol_fog_anisotropy", 0.55))
	_env.volumetric_fog_length = float(c.get("vol_fog_length", 56.0))
	if _sun != null:
		_sun.light_color = Color(str(c.get("moon_color", "#C2D2FF")))
		_sun.light_energy = float(c.get("moon_energy", 1.35))
		# Ombre réaliste (Juan David, 2026-12-14 : « comme dans la vraie vie », « par ciel nuageux légèrement diffuse ») :
		# la pénombre (PCSS, qualité haute) est nette au contact et s'élargit avec la distance ; sa largeur, le flou et
		# l'opacité suivent la couverture nuageuse du ciel quand l'arène la donne (`moon_shadow_for_cover`).
		var sh := c.duplicate()
		var cover := _sky_cover()
		if cover >= 0.0:
			sh.merge(moon_shadow_for_cover(cover), true)
		_sun.light_angular_distance = float(sh.get("moon_soft_deg", 0.9)) if high else 0.0
		# Flou du bord des ombres hors qualité haute (sans PCSS, le bord serait net : trait dur au sol, 2026-12-10)
		_sun.shadow_blur = float(sh.get("moon_shadow_blur", _classic.get("moon_blur", 1.0)))
		# Portée des cascades : plus courte = ombre plus fine près de la caméra
		_sun.shadow_opacity = float(sh.get("moon_shadow_opacity", _classic.get("moon_shadow_opacity", _sun.shadow_opacity)))
		_sun.directional_shadow_max_distance = float(c.get("moon_shadow_distance",
			_classic.get("moon_shadow_distance", _sun.directional_shadow_max_distance)))
		# Lumière principale basse (ombres longues, bible § 2 « Arène (début) ») : orientation du profil, sinon celle
		# de la scène ; et part de lumière qu'elle donne au brouillard volumétrique (rayons dans la brume)
		var r: Array = c.get("moon_rotation_deg", [])
		_sun.basis = Basis.from_euler(Vector3(deg_to_rad(float(r[0])), deg_to_rad(float(r[1])), deg_to_rad(float(r[2])))) \
			if r.size() == 3 else _classic.get("moon_basis", _sun.basis)
		_sun.light_volumetric_fog_energy = float(c.get("moon_fog_energy", _classic.get("moon_fog_energy", 1.0)))
	if c.has("fog_density"):
		_env.fog_density = float(c["fog_density"])
	elif _classic.has("fog_density"):
		_env.fog_density = _classic["fog_density"]
	# Brouillard de hauteur (audit AAA 2026-12-09, constat 6) : brume basse toujours active, toutes qualités (pas de
	# volumétrique) ; `fog_height` (m, plafond de la brume), `fog_height_density` (densité sous ce plafond)
	if c.has("fog_height_density"):
		_env.fog_enabled = true
		_env.fog_height = float(c.get("fog_height", 0.0))
		_env.fog_height_density = float(c["fog_height_density"])
	if _fill != null:
		var fe := float(c.get("fill_energy", 0.0))
		_fill.light_color = Color(str(c.get("fill_color", "#8FB0E0")))
		_fill.light_energy = fe
		var fr: Array = c.get("fill_rotation_deg", [-30.0, 215.0, 0.0])
		if fr.size() == 3:
			_fill.basis = Basis.from_euler(Vector3(deg_to_rad(float(fr[0])), deg_to_rad(float(fr[1])), deg_to_rad(float(fr[2]))))
		_fill.visible = fe > 0.0 and quality >= 1
	if _mats != null:
		_mats.stone_pale.set_shader_parameter("tint", Color(str(c.get("stone_pale_tint", "#8C8B8E"))))
		_mats.stone_mid.set_shader_parameter("tint", Color(str(c.get("stone_mid_tint", "#7A7A80"))))
		var ft := Color(str(c.get("floor_tint", "#D9D9D9")))
		_mats.floor_mat.set_shader_parameter("tint", Vector3(ft.r, ft.g, ft.b))
		_mats.floor_mat.set_shader_parameter("wet_amount", float(c.get("floor_wet", 0.7)))
	_set_candles(float(c.get("candle_energy", 3.0)))
	_set_braziers(c)
	if _rim != null:
		_rim.light_color = Color(str(c.get("rim_color", "#FFDDB8")))
		_rim.light_energy = float(c.get("rim_energy", 1.1))
		_rim.set_meta("elevation", deg_to_rad(float(c.get("rim_elevation_deg", 18.0))))
		_rim.visible = quality >= 1
	if _hero_light != null:
		_hero_light.light_color = Color(str(c.get("hero_light_color", "#DCE6FF")))
		_hero_light.light_energy = float(c.get("hero_light_energy", 1.4))
		_hero_light.omni_range = float(c.get("hero_light_range", 6.5))
		var o: Array = c.get("hero_light_offset", [0.0, 3.2, 1.6])
		_hero_offset = Vector3(float(o[0]), float(o[1]), float(o[2])) if o.size() == 3 else _hero_offset
		_hero_light.visible = quality >= 1
	if _vignette != null:
		var mat := (_vignette.get_child(0) as ColorRect).material as ShaderMaterial
		mat.set_shader_parameter("strength", float(c.get("vignette_alpha", 0.42)))
		mat.set_shader_parameter("tint", Color(str(c.get("vignette_color", "#05070F"))))
		ArenaGrade.apply_finish(mat, ArenaGrade.finish(), quality)
		_vignette.visible = true
	_apply_physics(c.get("physique", {}) as Dictionary)


## Physique de la lumière (retour de Juan David, 2026-12-12 : personnages « en aplats », sans ombre sur eux, pas en
## raccord avec l'ambiance ; « de la physique de lumière, pas une règle de code ») : bloc `lighting_peint* > physique`.
## Les lumières locales du décor (feux, haut-fourneau, alcôves) projettent des ombres : elles ne traversent plus les
## personnages. L'éclairage global SDFGI fait rebondir la lumière du décor et du ciel sur eux ; la lumière ambiante vient
## du ciel (haut clair, bas sombre) au lieu d'une couleur uniforme. Qualité ≥ `min_quality` ; bloc absent = inchangé.
func _apply_physics(p: Dictionary) -> void:
	if p.is_empty() or _env == null:
		return
	var on := quality >= int(p.get("min_quality", 2))
	_env.sdfgi_enabled = on and bool(p.get("sdfgi", true))
	_env.sdfgi_energy = float(p.get("sdfgi_energy", 1.0))
	_env.sdfgi_read_sky_light = true
	_env.sdfgi_use_occlusion = true
	if on and str(p.get("ambient_source", "")) == "sky":
		_env.ambient_light_source = Environment.AMBIENT_SOURCE_SKY
		_env.ambient_light_sky_contribution = float(p.get("sky_contribution", 1.0))
		_env.ambient_light_energy = float(p.get("sky_energy", _env.ambient_light_energy))
	else:
		_env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	var shadows := on and bool(p.get("local_shadows", true))
	for l in local_lights(get_parent(), float(p.get("min_energy", 1.5))):
		l.shadow_enabled = shadows
		l.shadow_blur = float(p.get("shadow_blur", 1.5))
		l.shadow_bias = float(p.get("shadow_bias", 0.05))
		l.shadow_normal_bias = float(p.get("shadow_normal_bias", 1.0))


## Lumières locales du décor de `root` (omni et projecteurs d'au moins `min_energy`) : ni celles des personnages
## (héros, ennemis, boss), ni les effets passagers. Pure (lecture de l'arbre).
##   ArenaLook.local_lights(arena, 1.5) → [Brasero1, …, LueurFocale]
static func local_lights(root: Node, min_energy: float) -> Array[Light3D]:
	var out: Array[Light3D] = []
	if root == null:
		return out
	for n in root.find_children("*", "Light3D", true, false):
		if n is DirectionalLight3D:
			continue
		var l := n as Light3D
		if l.light_energy < min_energy or _on_character(l):
			continue
		out.append(l)
	return out


static func _on_character(n: Node) -> bool:
	var p := n.get_parent()
	while p != null:
		if p.is_in_group("player") or p.is_in_group("enemy") or p.is_in_group("boss") or p.is_in_group("vfx"):
			return true
		p = p.get_parent()
	return false


## Le contre-jour vient de derrière les sujets, vers la caméra, un peu en plongée : il dessine un liseré sur les
## bords des silhouettes vues depuis la caméra de jeu, quelle que soit son orientation.
func _follow_camera() -> void:
	if _rim == null or not _rim.visible or not _rim.is_inside_tree():
		return
	var cam := get_viewport().get_camera_3d()
	if cam == null:
		return
	var f := -cam.global_basis.z
	f.y = 0.0
	if f.length() < 0.01:
		return
	var e := float(_rim.get_meta("elevation", 0.2))
	var travel := -f.normalized() * cos(e) + Vector3.DOWN * sin(e)
	_rim.global_basis = Basis.looking_at(travel, Vector3.UP)
	_follow_hero(f.normalized())


## La lumière du héros se place au-dessus de lui, côté caméra : elle sculpte le héros et les ennemis au contact, et
## marque sa position par une flaque de lumière au sol.
func _follow_hero(cam_forward: Vector3) -> void:
	if _hero_light == null or not _hero_light.visible or not _hero_light.is_inside_tree():
		return
	# Héros résolu une fois (puis seulement s'il disparaît) : pas de parcours du groupe à chaque image
	if _hero == null or not is_instance_valid(_hero) or not _hero.is_inside_tree():
		# Réessai au plus deux fois par seconde (pas de parcours du groupe « player » à chaque image)
		_hero_retry -= get_process_delta_time()
		if _hero_retry > 0.0:
			return
		_hero_retry = 0.5
		var feedback := get_node_or_null("/root/Feedback")
		_hero = feedback.call("local_hero_near", self) if feedback != null and feedback.has_method("local_hero_near") else null
		if _hero == null:
			return
	var hero := _hero
	var right := cam_forward.cross(Vector3.UP)
	_hero_light.global_position = hero.global_position + right * _hero_offset.x + Vector3.UP * _hero_offset.y \
		- cam_forward * _hero_offset.z


## Bougies de la Cour : relevées une fois (elles sont créées après l'habillage), énergie selon le rendu.
func _set_candles(energy: float) -> void:
	if _candles.is_empty():
		var arena := get_parent()
		if arena == null:
			return
		for n in arena.find_children("Bougies*", "OmniLight3D", true, false):
			_candles.append(n as OmniLight3D)
		if not _candles.is_empty():
			_candle_energy = _candles[0].light_energy
	if energy < 0.0:
		return
	for l in _candles:
		if is_instance_valid(l):
			l.light_energy = energy


func _refresh_candles() -> void:
	var c := _painted_cfg()
	_set_candles(-1.0)
	_set_candles(_candle_energy if look == 0 else float(c.get("candle_energy", 3.0)))
	_set_braziers(c)


## Braseros du bord de piste (audit AAA 2026-12-09, constat 6) : couleur, portée et énergie de base du profil
## d'éclairage (`brazier_color`, `brazier_range`, `brazier_energy`) ; la Cour fait vaciller autour de cette base.
## Rendu « Classique » ou qualité basse : `brazier_energy_low` (moins de lumières à calculer pèse peu : sans ombre).
func _set_braziers(c: Dictionary) -> void:
	var arena := get_parent()
	if arena == null:
		return
	_set_haze.call_deferred(c)   # l'arène peut encore monter ses enfants (premier réglage pendant _ready)
	var energy := float(c.get("brazier_energy", 3.0)) if look == 1 and quality >= 1 \
		else float(c.get("brazier_energy_low", c.get("brazier_energy", 3.0)))
	# Point focal : la lueur de l'astrolabe (Cour) ou celle du haut-fourneau (Fonderie, « LueurFocale »)
	var focal := arena.find_child("LueurAstrolabe", true, false) as OmniLight3D
	if focal == null:
		focal = arena.find_child("LueurFocale", true, false) as OmniLight3D
	if focal != null:
		focal.light_color = Color(str(c.get("focal_color", "#A8E6FF")))
		focal.light_energy = float(c.get("focal_energy", 6.0)) if look == 1 else 0.0
		focal.set_meta(&"base_energy", focal.light_energy)   # le haut-fourneau de la Fonderie la fait respirer
		focal.omni_range = float(c.get("focal_range", 34.0))
	for n in arena.find_children("Brasero*", "OmniLight3D", true, false):
		var l := n as OmniLight3D
		l.light_color = Color(str(c.get("brazier_color", "#FF9A4D")))
		l.omni_range = float(c.get("brazier_range", 11.0))
		l.set_meta(&"base_energy", energy)
		l.light_energy = energy


## Halo de fumée autour des feux (passe « AAA », 2026-12-14) : un volume de brouillard (FogVolume ellipsoïde) autour de
## chaque brasero et du point focal, que leur lumière éclaire (`light_volumetric_fog_energy`) : cônes de lumière dans la
## fumée au bord de la piste, centre dégagé. Réglages `lighting_peint* > haze` ; qualité haute et rendu peint seulement
## (le brouillard volumétrique n'existe qu'en qualité haute).
func _set_haze(c: Dictionary) -> void:
	var arena := get_parent()
	if arena == null or not is_inside_tree():
		return
	# Particules d'ambiance (cendres, escarbilles, poussière) : rendu peint, qualité moyenne ou plus
	if arena is Node3D:
		ArenaAtmosphere.build(arena as Node3D, c.get("atmosphere", []) as Array, look == 1 and quality >= 1)
	var old := arena.get_node_or_null("HaloFumee")
	if old != null:
		old.free()
	var h: Dictionary = c.get("haze", {})
	if h.is_empty() or look != 1 or quality < int(h.get("min_quality", 2)):
		return
	var root := Node3D.new()
	root.name = "HaloFumee"
	arena.add_child(root)
	var lights: Array[OmniLight3D] = []
	for n in arena.find_children("Brasero*", "OmniLight3D", true, false):
		lights.append(n as OmniLight3D)
	for n in lights:
		n.light_volumetric_fog_energy = float(h.get("light_fog_energy", 2.0))
		_haze_volume(root, n.global_position, h, "brazier")
	var focal := arena.find_child("LueurFocale", true, false) as OmniLight3D
	if focal == null:
		focal = arena.find_child("LueurAstrolabe", true, false) as OmniLight3D
	if focal != null and float(h.get("focal_radius", 0.0)) > 0.0:
		focal.light_volumetric_fog_energy = float(h.get("light_fog_energy", 2.0))
		_haze_volume(root, focal.global_position, h, "focal")


## Un volume de fumée ellipsoïde centré sur `at` (rayon `<kind>_radius` m, hauteur ×`height_scale`, densité
## `<kind>_density`, albédo `albedo`, fondu `edge_fade`, densité qui baisse en montant `height_falloff`).
static func _haze_volume(parent: Node3D, at: Vector3, h: Dictionary, kind: String) -> FogVolume:
	var r := float(h.get(kind + "_radius", 3.0))
	var v := FogVolume.new()
	v.name = "Fumee"
	v.shape = RenderingServer.FOG_VOLUME_SHAPE_ELLIPSOID
	v.size = Vector3(r * 2.0, r * 2.0 * float(h.get("height_scale", 1.2)), r * 2.0)
	var m := FogMaterial.new()
	m.density = float(h.get(kind + "_density", 0.05))
	m.albedo = Color(str(h.get("albedo", "#9A9590")))
	m.edge_fade = float(h.get("edge_fade", 0.6))
	m.height_falloff = float(h.get("height_falloff", 0.2))
	v.material = m
	parent.add_child(v)
	v.global_position = at + Vector3(0.0, float(h.get("lift", 0.5)), 0.0)
	return v

