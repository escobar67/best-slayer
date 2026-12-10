extends RefCounted
## Étalonnage commun des arènes (audit visuel du 2026-12-03, axe 1 : « les deux arènes semblent venir de deux jeux
## différents »). Une signature unique posée sur l'environnement de chaque arène, de jour comme de nuit : ombres
## froides tirées vers le bleu nuit et le cyan, hautes lumières chaudes tirées vers l'or (la palette de l'écran de
## préparation), grandes surfaces un peu désaturées ; de jour, brume et ciel teintés de bleu céleste.
## Présentation seulement (ADR-0005) : aucune règle ne lit ces valeurs. Réglages : `arena_grade.json > profiles`.
##
## La courbe de couleur est une table 1D (GradientTexture1D) : chaque canal est remappé seul, noir → `shadow`,
## gris moyen → `mid`, blanc → `highlight`. Coût : une lecture de texture dans le passage d'ajustements déjà actif.
##
## Exemple : `ArenaGrade.apply(env, "day")` à la fin de l'habillage d'une arène de jour.

const GameData := preload("res://src/core/game_data.gd")
const TelegraphDecal := preload("res://src/vfx/telegraph_decal.gd")
## Paramètre global de shader lu par les matériaux du décor (`decor_saturation.gdshaderinc`, project.godot
## [shader_globals]) : la désaturation progressive passe par lui, plus par l'Environment (audit du 2026-12-04, point 14).
const DECOR_GLOBAL := &"decor_saturation"

## Profil par moment de la journée ({} si absent ou données non chargées).
static func profile(id: String) -> Dictionary:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		return {}
	return (GameData.get_domain("arena_grade").get("profiles", {}) as Dictionary).get(id, {})


## Rampe de désaturation progressive du décor (`arena_grade.json > decor_desaturation` : start, end, time_s ; {} si
## absente ou données non chargées).
static func desaturation() -> Dictionary:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		return {}
	return GameData.get_domain("arena_grade").get("decor_desaturation", {})


## Finition de l'image commune des arènes (`arena_grade.json > finish`, rendu AAA du 2026-12-06) : netteté, aberration
## chromatique, grain de film, lus par `post_finish.gdshader` ({} si absente ou données non chargées).
## Exemple : `ArenaGrade.finish().get("sharpen", 0.0)` → 0,35.
static func finish() -> Dictionary:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		return {}
	return GameData.get_domain("arena_grade").get("finish", {})


## Pose la finition `f` (voir `finish`) sur le matériau de `post_finish.gdshader`. `quality` 0 (basse) : vignette seule,
## netteté, aberration et grain coupés. Valeurs absolues : rappelable sans rien accumuler.
## Exemple : `ArenaGrade.apply_finish(mat, ArenaGrade.finish(), 2)`.
static func apply_finish(mat: ShaderMaterial, f: Dictionary, quality: int) -> void:
	if mat == null:
		return
	var on := 1.0 if quality >= 1 else 0.0
	mat.set_shader_parameter("sharpen", float(f.get("sharpen", 0.0)) * on)
	mat.set_shader_parameter("aberration", float(f.get("aberration", 0.0)) * on)
	mat.set_shader_parameter("aberration_inner", float(f.get("aberration_inner", 0.45)))
	mat.set_shader_parameter("grain", float(f.get("grain", 0.0)) * on)
	mat.set_shader_parameter("grain_highlights", float(f.get("grain_highlights", 0.3)))
	mat.set_shader_parameter("grain_fps", float(f.get("grain_fps", 24.0)))


## Tonemapper commun des arènes (`arena_grade.json > tonemap`, audit du 2026-12-04, point 46) : AgX, exposition et point
## blanc AgX identiques pour la Cour, la Fonderie et le Radôme. Valeurs absolues : rappelable sans rien accumuler.
## Sans données chargées, pose AgX avec les réglages par défaut de Godot. Exemple : `ArenaGrade.apply_tonemap(env)`.
## API Godot 4.6+ : `tonemap_agx_white` et `tonemap_agx_contrast` (vérifiées sur 4.7.2, ClassDB).
static func apply_tonemap(env: Environment) -> void:
	if env == null:
		return
	var t: Dictionary = {}
	if GameData.get_state() != GameData.State.NOT_LOADED:
		t = GameData.get_domain("arena_grade").get("tonemap", {})
	env.tonemap_mode = Environment.TONE_MAPPER_AGX
	env.tonemap_exposure = float(t.get("exposure", 1.0))
	env.tonemap_agx_white = float(t.get("white", 16.29))
	env.tonemap_agx_contrast = float(t.get("agx_contrast", 1.25))


## Pose la saturation du décor (paramètre global `decor_saturation`) ; ignoré si le projet ne le déclare pas.
## Exemple : `ArenaGrade.set_decor_saturation(1.0)` en quittant la Cour (hub et autres arènes en pleine couleur).
static func set_decor_saturation(value: float) -> void:
	if ProjectSettings.has_setting("shader_globals/" + DECOR_GLOBAL):
		RenderingServer.global_shader_parameter_set(DECOR_GLOBAL, value)


## Saturation du décor à `elapsed` secondes de partie : rampe `start` → `end` sur `time_s`, toujours bornée
## par le `saturation_cap` du profil `p` (audit du 2026-12-04, point 14 : la rampe écrasait le plafond). Pure.
## Exemple : profil de jour (plafond 0,94), rampe 1,0 → 0,72 sur 1500 s : 0,94 à 0 s, 0,86 à 750 s, 0,72 à 1500 s.
static func saturation_at(elapsed: float, ramp: Dictionary, p: Dictionary) -> float:
	var time_s := maxf(float(ramp.get("time_s", 1500.0)), 0.001)
	var sat := lerpf(float(ramp.get("start", 1.0)), float(ramp.get("end", 0.72)), clampf(elapsed / time_s, 0.0, 1.0))
	if p.has("saturation_cap"):
		sat = minf(sat, float(p["saturation_cap"]))
	return sat


## Table de couleur d'un profil : 3 arrêts (0, `mid_at`, 1). Pure, testable sans rendu.
## Courbe en S (audit AAA 2026-12-09, constat 6) : si le profil donne `s_stops` (liste de [position 0-1, "#couleur"],
## positions croissantes), ces arrêts remplacent les trois arrêts : un bas-médium plus sombre et un haut-médium plus
## clair que la droite tirent les ombres vers le bas et les lumières vers le haut (plus de contraste au milieu).
## Exemple : `{"s_stops": [[0.0, "#000000"], [0.3, "#303030"], [0.7, "#D0D0D0"], [1.0, "#FFFFFF"]]}` → 4 arrêts.
static func curve(p: Dictionary) -> GradientTexture1D:
	var g := Gradient.new()
	var stops: Array = p.get("s_stops", [])
	if stops.size() >= 2:
		var offs := PackedFloat32Array()
		var cols := PackedColorArray()
		for s: Array in stops:
			offs.append(clampf(float(s[0]), 0.0, 1.0))
			cols.append(Color(str(s[1])))
		g.offsets = offs
		g.colors = cols
	else:
		g.offsets = PackedFloat32Array([0.0, clampf(float(p.get("mid_at", 0.5)), 0.05, 0.95), 1.0])
		g.colors = PackedColorArray([Color(str(p.get("shadow", "#000000"))), Color(str(p.get("mid", "#808080"))),
				Color(str(p.get("highlight", "#FFFFFF")))])
	var tex := GradientTexture1D.new()
	tex.gradient = g
	tex.width = 256
	return tex


## Ambiance commune des arènes (`arena_grade.json > ambiance`, plan graphique étape 1 du 2026-12-07) : lueur, SSAO,
## SSIL et brouillard volumétrique léger, mêmes valeurs pour la Cour, la Fonderie et le Radôme. Un profil peut en
## corriger quelques clés (`profiles.<id>.ambiance`). Pure ; {} si absente ou données non chargées.
## Exemple : `ArenaGrade.ambiance("fonderie").get("glow_intensity")` → 0,75.
static func ambiance(id: String) -> Dictionary:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		return {}
	var a: Dictionary = (GameData.get_domain("arena_grade").get("ambiance", {}) as Dictionary).duplicate()
	a.merge(profile(id).get("ambiance", {}) as Dictionary, true)
	return a


## Pose l'ambiance `a` (voir `ambiance`) sur `env` : réglages seulement, jamais les cases *_enabled, qui restent aux
## options vidéo et à la qualité des effets de chaque arène. Valeurs absolues : rappelable sans rien accumuler.
## Exemple : `ArenaGrade.apply_ambiance(env, ArenaGrade.ambiance("day"))`.
static func apply_ambiance(env: Environment, a: Dictionary) -> void:
	if env == null or a.is_empty():
		return
	env.glow_intensity = float(a.get("glow_intensity", env.glow_intensity))
	env.glow_bloom = float(a.get("glow_bloom", env.glow_bloom))
	env.glow_hdr_threshold = float(a.get("glow_threshold", env.glow_hdr_threshold))
	env.ssao_radius = float(a.get("ssao_radius", env.ssao_radius))
	env.ssao_intensity = float(a.get("ssao_intensity", env.ssao_intensity))
	env.ssao_power = float(a.get("ssao_power", env.ssao_power))
	env.ssao_detail = float(a.get("ssao_detail", env.ssao_detail))
	env.ssil_radius = float(a.get("ssil_radius", env.ssil_radius))
	env.ssil_intensity = float(a.get("ssil_intensity", env.ssil_intensity))
	env.volumetric_fog_density = float(a.get("vol_fog_density", env.volumetric_fog_density))
	env.volumetric_fog_anisotropy = float(a.get("vol_fog_anisotropy", env.volumetric_fog_anisotropy))
	env.volumetric_fog_length = float(a.get("vol_fog_length", env.volumetric_fog_length))
	env.volumetric_fog_sky_affect = float(a.get("vol_fog_sky_affect", env.volumetric_fog_sky_affect))
	env.adjustment_contrast = float(a.get("contrast", env.adjustment_contrast))


## Pose l'étalonnage du profil `id` sur `env`. Sans profil, ne change rien. Les arènes rappellent cette fonction après
## chaque réglage vidéo qui réécrit leur environnement ; elle n'accumule rien (valeurs absolues, saturation bornée).
## `cap_environment` faux : le plafond de saturation n'est pas posé sur l'environnement, l'arène le porte sur son décor
## (`saturation_at` → `set_decor_saturation`, la Cour) ; effets, ennemis, héros gardent alors leur saturation.
## `with_ambiance` faux : l'ambiance commune (`apply_ambiance`) n'est pas posée (rendu « Classique » de comparaison).
static func apply(env: Environment, id: String, cap_environment := true, with_ambiance := true) -> void:
	var p := profile(id)
	# Les télégraphes au sol suivent le même moment de la journée (audit du 2026-12-04, point 26) ; un profil d'arène
	# (« radome ») peut nommer celui de ses télégraphes (`telegraph_profile`, ex. « day ») : mêmes télégraphes, courbe à lui
	TelegraphDecal.set_light_profile(str(p.get("telegraph_profile", id)))
	if env == null or p.is_empty():
		return
	if with_ambiance:
		apply_ambiance(env, ambiance(id))
	env.adjustment_enabled = true
	env.adjustment_color_correction = curve(p)
	if cap_environment and p.has("saturation_cap"):
		env.adjustment_saturation = minf(env.adjustment_saturation, float(p["saturation_cap"]))
	if p.has("fog_color"):
		env.fog_enabled = true
		env.fog_light_color = Color(str(p["fog_color"]))
	if p.has("fog_density_min"):
		env.fog_density = maxf(env.fog_density, float(p["fog_density_min"]))
	if p.has("fog_sky_affect"):
		env.fog_sky_affect = float(p["fog_sky_affect"])
	if p.has("fog_aerial_perspective"):
		env.fog_aerial_perspective = float(p["fog_aerial_perspective"])
	if p.has("vol_fog_albedo"):
		env.volumetric_fog_albedo = Color(str(p["vol_fog_albedo"]))
