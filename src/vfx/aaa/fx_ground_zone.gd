extends Node3D
## Effet en couches d'une zone de danger au sol (retour AAA de Juan David du 2026-12-10 : « la flaque feu n'est pas
## bien, on cherche un résultat AAA »). Remplace, pendant la vie de la zone, le disque de télégraphe et les relances de
## planches par :
##   1. un sol peint (`fx_zone_ground.gdshader`) : brûlure, veines de lave, bord qui brûle / brûlure électrique / bain
##      d'acide, avec naissance (la zone s'étend, chauffée à blanc) et fin (refroidit, s'évapore, se dissout) ;
##   2. des couches de particules continues (`fx_zone_particle.gdshader`, `fx_zone_smoke.gdshader`) : flammes peintes,
##      braises, fumée éclairée par dessous ; arcs et étincelles ; bulles et vapeur ;
##   3. une lumière qui vacille (OmniLight3D, sans ombre) ;
##   4. l'air qui tremble au-dessus du feu (`fx_zone_haze.gdshader`, qualité haute).
## Textures : atlas tirés du Particle Pack de Kenney (CC0, `assets/vfx/textures_cc0/`, voir `assets/vfx/CREDITS.md`).
## Tout est lu dans `feedback.json > zones` (sortes, couches, durées, couleurs, budgets). Le genre de la zone vient de
## sa couleur (`kind_of`), seule information répliquée chez l'invité : chaque client joue son propre effet.
##
## Visuel local (ADR-0005) : nœud du groupe « fx », marqué `fx_local`, jamais répliqué, aucun hasard de jeu (la graine
## vient de la position). Budget : au plus `max_rich` zones portent des particules et au plus `max_lights` une lumière ;
## au-delà, le sol peint seul. Les émetteurs suivent l'arrêt sur image (`FxFreeze`).
##
## Exemple (hazard.gd) :
##   var fx := FxGroundZone.create(get_parent(), global_position, radius, color, "fire", 2, false)
##   fx.end()   # quand la flaque s'éteint : fin animée puis libération

const GameData := preload("res://src/core/game_data.gd")
const DangerPalette := preload("res://src/core/danger_palette.gd")
const FxFreeze := preload("res://src/vfx/aaa/fx_freeze.gd")
const SHADER_GROUND := preload("res://assets/shaders/fx_zone_ground.gdshader")
const SHADER_PARTICLE := preload("res://assets/shaders/fx_zone_particle.gdshader")
const SHADER_SMOKE := preload("res://assets/shaders/fx_zone_smoke.gdshader")
const SHADER_HAZE := preload("res://assets/shaders/fx_zone_haze.gdshader")
## Marque des nœuds de télégraphe locaux (même clé que `TelegraphDecal.LOCAL_META`)
const LOCAL_META := &"fx_local"
const KINDS := ["fire", "lightning", "acid"]

## Configuration injectée (tests) ; vide = feedback.json > zones
static var override_cfg := {}
static var _rich_alive := 0
static var _lights_alive := 0
static var _textures := {}

## Genre de la zone ("fire", "lightning", "acid")
var kind := "fire"
var radius := 1.5
## Couleur affichée (après le mode daltonien)
var tint := Color.ORANGE
var quality := 2
var photo := false
var rich := false
var ground: MeshInstance3D
var light: OmniLight3D
var haze: MeshInstance3D
var emitters: Array[GPUParticles3D] = []

var _k := {}
var _mat: ShaderMaterial
var _age := 0.0
var _birth_s := 0.3
var _death_s := 0.6
var _dying := -1.0
var _burst := 0.0
var _burst_s := 0.5
var _seed := 0.0
var _light_energy := 0.0
var _has_light_slot := false
var _burst_done := false


## `feedback.json > zones` ({} si absent).
static func cfg() -> Dictionary:
	if not override_cfg.is_empty():
		return override_cfg
	if GameData.get_state() == GameData.State.NOT_LOADED:
		return {}
	var c: Variant = GameData.get_domain("feedback").get("zones", {})
	return c if c is Dictionary else {}


## Vrai si l'effet en couches est actif (`zones > enabled`).
static func enabled() -> bool:
	var c := cfg()
	return not c.is_empty() and bool(c.get("enabled", true))


## Réglages du genre `k` ({} si inconnu).
static func kind_cfg(k: String) -> Dictionary:
	var ks: Variant = cfg().get("kinds", {})
	var d: Variant = (ks as Dictionary).get(k, {}) if ks is Dictionary else {}
	return d if d is Dictionary else {}


## Genre d'une zone d'après sa couleur (avant mode daltonien) : rôle de danger (`DangerPalette.role_of` dans `palette` =
## feedback.json > colorblind) traduit par `zones > roles`, sinon une couleur connue de `zones > alias_colors` (flaque
## d'acide sombre de la Mère-Crachat). "" si aucun. Pure sur la configuration.
##   kind_of(Color(1.0, 0.5, 0.1), palette) == "fire"
static func kind_of(color: Color, palette: Dictionary) -> String:
	var roles: Dictionary = cfg().get("roles", {}) if cfg().get("roles") is Dictionary else {}
	var role := DangerPalette.role_of(color, palette)
	if role != "" and roles.has(role):
		return str(roles[role])
	var aliases: Dictionary = cfg().get("alias_colors", {}) if cfg().get("alias_colors") is Dictionary else {}
	var tol := float(cfg().get("alias_tolerance", 0.12))
	for hex: String in aliases:
		var a := Color(hex)
		if Vector3(color.r - a.r, color.g - a.g, color.b - a.b).length() <= tol:
			return str(aliases[hex])
	return ""


## Nombre de particules d'une couche pour une zone de rayon `r` (m) en qualité `q` : surface × `per_m2`, bornée par
## `max`, réduite de moitié en qualité basse ; 0 si la couche demande une qualité plus haute. Pure.
##   layer_amount({"per_m2": 2.0, "max": 16}, 1.5, 2) == 14
static func layer_amount(layer: Dictionary, r: float, q: int) -> int:
	if q < int(layer.get("min_quality", 0)):
		return 0
	var n := roundi(PI * r * r * float(layer.get("per_m2", 1.0)))
	n = clampi(n, int(layer.get("min", 1)), int(layer.get("max", 16)))
	if q <= 0:
		n = maxi(n / 2, 1)
	return n


## Particules au plus d'une zone du genre `k` et de rayon `r` en qualité `q` (budget, tests). Pure.
static func particles_of(k: String, r: float, q := 2) -> int:
	var n := 0
	for l: Variant in kind_cfg(k).get("layers", []):
		if l is Dictionary:
			n += layer_amount(l, r, q)
	return n


## Zones vivantes qui portent particules (tests, diagnostic).
static func rich_alive() -> int:
	return _rich_alive


## Lumières de zone allumées (tests, diagnostic).
static func lights_alive() -> int:
	return _lights_alive


## Remet les compteurs à zéro (tests).
static func reset_counters() -> void:
	_rich_alive = 0
	_lights_alive = 0


## Crée l'effet du genre `k` sous `parent` au point `pos` (au sol). `color` = couleur de la zone (le mode daltonien est
## appliqué ici) ; `q` = qualité des effets 0-2 ; `photo` = mode photosensible. null si désactivé ou genre inconnu.
static func create(parent: Node, pos: Vector3, r: float, color: Color, k: String, q := 2,
		photosensitive := false) -> Node3D:
	if parent == null or not parent.is_inside_tree() or not enabled() or kind_cfg(k).is_empty():
		return null
	var fx: Node3D = (load("res://src/vfx/aaa/fx_ground_zone.gd") as GDScript).new()
	fx.set("kind", k)
	fx.set("radius", maxf(r, 0.1))
	fx.set("tint", DangerPalette.adapt(color))
	fx.set("quality", clampi(q, 0, 2))
	fx.set("photo", photosensitive)
	fx.name = "GroundZone_" + k
	fx.add_to_group(&"fx")
	fx.set_meta(LOCAL_META, true)
	parent.add_child(fx)
	fx.global_position = pos
	fx.call("_build")
	return fx


## Avance de la charge d'une zone qui explose (0 → 1 pendant l'avertissement ; foudre de l'Instable).
func set_charge(t: float) -> void:
	if _mat != null:
		_mat.set_shader_parameter("charge", clampf(t, 0.0, 1.0))
	if light != null:
		light.light_energy = _light_energy * float(_k.get("light", {}).get("charge_mult", 0.6)) * clampf(t, 0.0, 1.0)


## Éclat d'une zone qui explose : lumière et sol au plus fort puis qui retombent (`burst_s`), gerbes des couches
## `on_burst`. Le mode photosensible adoucit l'éclat (`zones > photosensitive_mult`).
func burst() -> void:
	_burst = 1.0
	_burst_done = true
	if _mat != null:
		_mat.set_shader_parameter("charge", 0.0)
		_mat.set_shader_parameter("after", 1.0)
	for p in emitters:
		if bool(p.get_meta(&"on_burst", false)):
			p.restart()
			FxFreeze.mark(p)


## Fin animée : les émetteurs s'arrêtent, le sol refroidit et se dissout en `death_s`, puis le nœud se libère.
## Sans effet si la fin est déjà lancée.
func end() -> void:
	if _dying >= 0.0 or not is_inside_tree():
		return
	_dying = 0.0
	for p in emitters:
		p.emitting = false
	_release_slots()


## Fin animée lancée dans `seconds` s (zone qui explose : la brûlure reste au sol puis s'éteint).
func end_after(seconds: float) -> void:
	if not is_inside_tree():
		return
	get_tree().create_timer(maxf(seconds, 0.0), false).timeout.connect(end)


## Opacité du corps de la zone × `k` (flaques nombreuses plus discrètes, `hazard.gd > active_alpha`).
func set_body_scale(k: float) -> void:
	if _mat != null:
		var g: Dictionary = _k.get("ground", {}) if _k.get("ground") is Dictionary else {}
		_mat.set_shader_parameter("body_alpha", float(g.get("body_alpha", 0.8)) * clampf(k, 0.0, 1.5))


## Vrai pendant la fin animée.
func is_ending() -> bool:
	return _dying >= 0.0


func _exit_tree() -> void:
	_release_slots()


func _release_slots() -> void:
	if rich:
		rich = false
		_rich_alive = maxi(_rich_alive - 1, 0)
	if _has_light_slot:
		_has_light_slot = false
		_lights_alive = maxi(_lights_alive - 1, 0)


func _build() -> void:
	var c := cfg()
	_k = kind_cfg(kind)
	_seed = fposmod(global_position.x * 0.731 + global_position.z * 1.379, 1.0)
	_birth_s = maxf(float(_k.get("birth_s", 0.3)), 0.01)
	_death_s = maxf(float(_k.get("death_s", 0.6)), 0.01)
	_burst_s = maxf(float(_k.get("burst_s", 0.5)), 0.01)
	_build_ground(c)
	if _rich_alive < int(c.get("max_rich", 8)):
		rich = true
		_rich_alive += 1
		for l: Variant in _k.get("layers", []):
			if l is Dictionary:
				_build_layer(l)
		var lc: Variant = _k.get("light", {})
		if lc is Dictionary and not (lc as Dictionary).is_empty() and quality >= int(lc.get("min_quality", 0)) \
				and _lights_alive < int(c.get("max_lights", 4)):
			_build_light(lc)
		var hz: Variant = _k.get("haze", {})
		if hz is Dictionary and not (hz as Dictionary).is_empty() and quality >= int(hz.get("min_quality", 2)):
			_build_haze(hz)


static func _tex(path: String) -> Texture2D:
	if path == "":
		return null
	if not _textures.has(path):
		_textures[path] = load(path) as Texture2D if ResourceLoader.exists(path) else null
	return _textures[path]


func _build_ground(c: Dictionary) -> void:
	var g: Dictionary = _k.get("ground", {}) if _k.get("ground") is Dictionary else {}
	var extent := float(_k.get("extent", 1.4))
	var plane := PlaneMesh.new()
	plane.size = Vector2.ONE * radius * 2.0 * extent
	ground = MeshInstance3D.new()
	ground.name = "Ground"
	ground.mesh = plane
	ground.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	ground.position.y = float(c.get("ground_height", 0.035))
	_mat = ShaderMaterial.new()
	_mat.shader = SHADER_GROUND
	_mat.set_shader_parameter("ground_tex", _tex(str(c.get("ground_tex", ""))))
	_mat.set_shader_parameter("atlas_tex", _tex(str(c.get("atlas_tex", ""))))
	_mat.set_shader_parameter("noise_tex", _tex(str(c.get("noise_tex", ""))))
	_mat.set_shader_parameter("kind", KINDS.find(kind))
	_mat.set_shader_parameter("tint", tint)
	_mat.set_shader_parameter("hot", Color(str(_k.get("hot", "#FFE2A0"))))
	_mat.set_shader_parameter("dark", Color(str(_k.get("dark", "#0D0604"))))
	_mat.set_shader_parameter("radius_m", radius)
	_mat.set_shader_parameter("extent", extent)
	_mat.set_shader_parameter("seed", _seed)
	_mat.set_shader_parameter("birth", 0.0)
	_mat.set_shader_parameter("photo", 1.0 if photo else 0.0)
	for key: String in ["energy", "rim_energy", "body_alpha", "cell_m", "flow_speed", "crack_count", "crack_width_m",
			"acid_bite"]:
		if g.has(key):
			_mat.set_shader_parameter(key, float(g[key]))
	# Sous les marques des boss et les télégraphes P1 (dessinés après)
	_mat.render_priority = int(c.get("render_priority", -1))
	ground.material_override = _mat
	add_child(ground)


func _build_layer(l: Dictionary) -> void:
	var n := layer_amount(l, radius, quality)
	if n <= 0:
		return
	var p := GPUParticles3D.new()
	p.name = "Layer_" + str(l.get("layer", "fx"))
	p.amount = n
	var life: Array = l.get("life_s", [0.8, 1.2])
	p.lifetime = maxf(float(life[1]), 0.05)
	p.randomness = clampf(1.0 - float(life[0]) / maxf(float(life[1]), 0.01), 0.0, 1.0)
	var on_burst := bool(l.get("on_burst", false))
	p.one_shot = on_burst
	p.explosiveness = float(l.get("explosiveness", 1.0 if on_burst else 0.0))
	p.emitting = not on_burst
	p.local_coords = false
	p.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	p.visibility_aabb = AABB(Vector3(-radius - 2.0, -1.0, -radius - 2.0), Vector3(radius * 2.0 + 4.0, 6.0, radius * 2.0 + 4.0))
	p.set_meta(&"on_burst", on_burst)
	p.position.y = float(l.get("up", 0.0))
	var pm := ParticleProcessMaterial.new()
	var ring: Array = l.get("ring", [0.0, 0.9])
	pm.emission_shape = ParticleProcessMaterial.EMISSION_SHAPE_RING
	pm.emission_ring_axis = Vector3.UP
	pm.emission_ring_height = 0.0
	pm.emission_ring_inner_radius = float(ring[0]) * radius
	pm.emission_ring_radius = float(ring[1]) * radius
	pm.direction = Vector3.UP
	pm.spread = float(l.get("spread", 15.0))
	var sp: Array = l.get("speed", [0.1, 0.3])
	pm.initial_velocity_min = float(sp[0])
	pm.initial_velocity_max = float(sp[1])
	pm.gravity = Vector3(0.0, float(l.get("gravity", 0.0)), 0.0)
	pm.damping_min = float(l.get("damping", 0.0))
	pm.damping_max = float(l.get("damping", 0.0))
	var sz: Array = l.get("size", [0.5, 0.8])
	pm.scale_min = float(sz[0])
	pm.scale_max = float(sz[1])
	var grow: Array = l.get("grow", [1.0, 1.0])
	var curve := Curve.new()
	curve.max_value = maxf(maxf(float(grow[0]), float(grow[1])), 1.0)
	curve.add_point(Vector2(0.0, float(grow[0])))
	curve.add_point(Vector2(1.0, float(grow[1])))
	var ct := CurveTexture.new()
	ct.curve = curve
	pm.scale_curve = ct
	pm.angle_min = -180.0 if bool(l.get("rot", true)) else 0.0
	pm.angle_max = 180.0 if bool(l.get("rot", true)) else 0.0
	# Hasard de la particule (case de l'atlas, rythme) lu par le shader dans INSTANCE_CUSTOM.z
	pm.anim_offset_min = 0.0
	pm.anim_offset_max = 1.0
	pm.anim_speed_min = 0.0
	pm.anim_speed_max = 0.0
	if float(l.get("turbulence", 0.0)) > 0.0:
		pm.turbulence_enabled = true
		pm.turbulence_noise_strength = float(l.get("turbulence", 1.0))
		pm.turbulence_noise_scale = float(l.get("turbulence_scale", 2.0))
		pm.turbulence_influence_min = 0.05
		pm.turbulence_influence_max = 0.2
	var mode := str(l.get("mode", "flame"))
	pm.particle_flag_align_y = mode == "ember"
	var col := Color(str(l["color"])) if l.has("color") else tint
	col.a = float(l.get("alpha", 1.0))
	pm.color = col
	var g := Gradient.new()
	g.set_color(0, Color(1, 1, 1, 0))
	g.add_point(float(l.get("fade_in", 0.1)), Color(1, 1, 1, 1))
	g.add_point(float(l.get("fade_out", 0.8)), Color(1, 1, 1, 1))
	g.set_color(g.get_point_count() - 1, Color(1, 1, 1, 0))
	var gt := GradientTexture1D.new()
	gt.gradient = g
	pm.color_ramp = gt
	p.process_material = pm
	var quad := QuadMesh.new()
	quad.size = Vector2.ONE
	p.draw_pass_1 = quad
	p.material_override = _layer_material(l, mode)
	add_child(p)
	FxFreeze.mark(p)
	emitters.append(p)


func _layer_material(l: Dictionary, mode: String) -> ShaderMaterial:
	var c := cfg()
	var m := ShaderMaterial.new()
	m.set_shader_parameter("atlas_tex", _tex(str(c.get("atlas_tex", ""))))
	m.set_shader_parameter("noise_tex", _tex(str(c.get("noise_tex", ""))))
	if mode == "smoke":
		m.shader = SHADER_SMOKE
		m.set_shader_parameter("smoke", Color(str(l.get("smoke", "#121010"))))
		m.set_shader_parameter("underglow", float(l.get("underglow", 1.4)))
		m.set_shader_parameter("max_alpha", float(l.get("max_alpha", 0.55)))
		return m
	m.shader = SHADER_PARTICLE
	m.set_shader_parameter("mode", ["flame", "ember", "arc", "bubble"].find(mode))
	m.set_shader_parameter("hot", Color(str(l.get("hot", _k.get("hot", "#FFE2A0")))))
	m.set_shader_parameter("edge", Color(str(l.get("edge", "#5A0A03"))))
	var e := float(l.get("energy", 2.0))
	if photo and bool(l.get("flash", false)):
		e *= float(c.get("photosensitive_mult", 0.5))
	m.set_shader_parameter("energy", e)
	m.set_shader_parameter("stretch", float(l.get("stretch", 3.0)))
	m.set_shader_parameter("tall", float(l.get("tall", 1.35)))
	m.set_shader_parameter("tall_jitter", float(l.get("tall_jitter", 0.45)))
	m.set_shader_parameter("sway", float(l.get("sway", 0.12)))
	m.set_shader_parameter("warp", float(l.get("warp", 0.09)))
	m.set_shader_parameter("photo", 1.0 if photo else 0.0)
	return m


func _build_light(lc: Dictionary) -> void:
	light = OmniLight3D.new()
	light.name = "Light"
	light.light_color = Color(str(lc["color"])) if lc.has("color") else tint.lerp(Color.WHITE, float(lc.get("white", 0.2)))
	light.omni_range = radius * float(lc.get("range_mult", 2.5))
	light.omni_attenuation = float(lc.get("attenuation", 1.4))
	light.shadow_enabled = false
	light.position.y = float(lc.get("height", 0.6))
	_light_energy = float(lc.get("energy", 2.0))
	light.light_energy = 0.0
	add_child(light)
	_has_light_slot = true
	_lights_alive += 1


func _build_haze(hz: Dictionary) -> void:
	haze = MeshInstance3D.new()
	haze.name = "Haze"
	var q := QuadMesh.new()
	q.size = Vector2(radius * 2.0, radius * float(hz.get("height_mult", 1.2)))
	q.center_offset = Vector3(0.0, q.size.y * 0.5, 0.0)
	haze.mesh = q
	haze.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var m := ShaderMaterial.new()
	m.shader = SHADER_HAZE
	m.set_shader_parameter("noise_tex", _tex(str(cfg().get("noise_tex", ""))))
	m.set_shader_parameter("distortion", float(hz.get("distortion", 0.008)))
	m.set_shader_parameter("ripple", float(hz.get("ripple", 1.0)))
	m.set_shader_parameter("scroll", float(hz.get("scroll", 0.9)))
	m.set_shader_parameter("seed", _seed)
	m.set_shader_parameter("strength", 0.0)
	haze.material_override = m
	add_child(haze)


## Enveloppe de la zone à l'âge `age` (s) : 0 → 1 pendant la naissance, 1, puis 1 → 0 pendant la fin (`dying` = temps
## écoulé depuis `end()`, < 0 si la fin n'est pas lancée). Pure.
##   envelope(0.15, -1.0, 0.3, 0.6) == 0.5
static func envelope(age: float, dying: float, birth_s: float, death_s: float) -> float:
	var e := clampf(age / maxf(birth_s, 0.001), 0.0, 1.0)
	if dying >= 0.0:
		e *= 1.0 - clampf(dying / maxf(death_s, 0.001), 0.0, 1.0)
	return e


func _process(delta: float) -> void:
	_age += delta
	if _dying >= 0.0:
		_dying += delta
	var b := clampf(_age / _birth_s, 0.0, 1.0)
	var d := clampf(_dying / _death_s, 0.0, 1.0) if _dying >= 0.0 else 0.0
	if _burst > 0.0:
		_burst = maxf(_burst - delta / _burst_s, 0.0)
	var flash := _burst * (float(cfg().get("photosensitive_mult", 0.5)) if photo else 1.0)
	if _mat != null:
		_mat.set_shader_parameter("birth", b)
		_mat.set_shader_parameter("death", d)
		_mat.set_shader_parameter("burst", flash)
	var env := envelope(_age, _dying, _birth_s, _death_s)
	# Zone qui explose : pas de lumière continue avant l'éclat (la charge la règle dans set_charge)
	if light != null and (kind != "lightning" or _burst_done):
		var lc: Dictionary = _k.get("light", {})
		var fl := float(lc.get("flicker", 0.3))
		var t := _age * float(lc.get("flicker_hz", 8.0)) + _seed * 31.0
		# Vacillement : trois sinus de périodes premières entre elles (pas de hasard, rien de répliqué)
		var wobble := 0.5 * sin(t) + 0.3 * sin(t * 2.31 + 1.7) + 0.2 * sin(t * 5.13 + 0.4)
		var steady := float(lc.get("after_mult", 1.0)) if _burst_done else 1.0
		light.light_energy = _light_energy * (env * steady * (1.0 - fl * 0.5 + fl * 0.5 * wobble) \
				+ flash * float(lc.get("burst_mult", 0.0))) * (1.0 - d)
	if haze != null:
		(haze.material_override as ShaderMaterial).set_shader_parameter("strength", env)
	if _dying >= _death_s + _max_life():
		queue_free()


func _max_life() -> float:
	var m := 0.0
	for p in emitters:
		m = maxf(m, p.lifetime)
	return m
