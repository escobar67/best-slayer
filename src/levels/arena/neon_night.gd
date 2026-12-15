extends Node
## Mutateur « Nuit Néon » (GDD Mutateurs de partie R3, Visual/Audio Requirements) — présentation seulement.
## Quand le crochet « neon_night » est actif, l'arène s'assombrit (ambiance, soleil, exposition, brouillard)
## sans jamais passer sous le plancher de visibilité, et chaque ennemi porte une lueur à la couleur de
## son attaque, plus vive pendant qu'il la prépare. Réglages : mutators.json → « neon_night ».

const GameData := preload("res://src/core/game_data.gd")

const HOOK := "neon_night"
const LIGHT_NAME := "NeonNightGlow"
const HERO_LIGHT_NAME := "NeonNightHalo"

var active := false
## Forcé par le mode Débordement (malédiction « Brouillard » sur l'équipe du joueur de ce poste), en plus du mutateur.
var forced := false
var _fade: Tween
var _fade_to := {}

var _cfg := {}
var _env: Environment
var _sun: DirectionalLight3D
var _server: Node
var _waves: Node
var _base := {}
var _lights: Array[OmniLight3D] = []
var _hero_lights: Array[OmniLight3D] = []


func _ready() -> void:
	var arena := get_parent().get_parent() if get_parent() != null else null
	if arena == null:
		return
	add_to_group("neon_night")
	_cfg = GameData.get_domain("mutators").get("neon_night", {})
	var we := arena.get_node_or_null("WorldEnvironment") as WorldEnvironment
	_env = we.environment if we != null else null
	_sun = arena.get_node_or_null("Sun") as DirectionalLight3D
	_server = arena.get_node_or_null("MatchServer")
	_waves = arena.get_node_or_null("WaveManager")
	if _waves != null:
		_waves.connect("enemy_spawned", _on_enemy_spawned)
		_waves.connect("boss_spawned", _on_enemy_spawned)
	if _server != null and _server.has_signal("mutators_changed"):
		_server.connect("mutators_changed", refresh)
	refresh.call_deferred()


## Malédiction « Brouillard » (Débordement) : la nuit tombe ou se lève en fondu de `curse_fade_s` secondes. Un fondu
## en cours est d'abord mené à son terme (sinon `_base` serait pris sur des valeurs à moitié sombres) ; la nuit est
## retirée puis reposée pour que la brume de la malédiction s'ajoute ou s'en aille aussi quand le mutateur Nuit néon est
## déjà actif.
func set_forced(on: bool) -> void:
	if on == forced:
		return
	_finish_fade()
	var before := _snapshot()
	forced = on
	if active:
		active = false
		_restore()
	refresh()
	var after := _snapshot()
	var fade := float(_cfg.get("curse_fade_s", 1.2))
	if before.is_empty() or fade <= 0.0 or not is_inside_tree():
		return
	_fade_to = after
	_put(before)
	if _env != null:
		_env.fog_enabled = bool(before.get("fog_on", false)) or bool(after.get("fog_on", false))
	_fade = create_tween().set_parallel(true).set_trans(Tween.TRANS_SINE)
	for key: String in after:
		if key == "fog_on":
			continue
		var obj: Object = _sun if key == "sun" else _env
		var prop: String = {"ambient": "ambient_light_energy", "exposure": "tonemap_exposure", "fog": "fog_density",
			"fog_color": "fog_light_color", "sky": "background_energy_multiplier", "sun": "light_energy"}[key]
		_fade.tween_property(obj, prop, after[key], fade)
	_fade.chain().tween_callback(_finish_fade)


## Termine net un fondu en cours (valeurs d'arrivée posées).
func _finish_fade() -> void:
	if _fade != null and _fade.is_valid():
		_fade.kill()
	_fade = null
	if not _fade_to.is_empty():
		_put(_fade_to)
		_fade_to = {}


func _snapshot() -> Dictionary:
	var out := {}
	if _env != null:
		out = {"fog_on": _env.fog_enabled, "ambient": _env.ambient_light_energy, "exposure": _env.tonemap_exposure, "fog": _env.fog_density,
			"fog_color": _env.fog_light_color, "sky": _env.background_energy_multiplier}
	if _sun != null:
		out["sun"] = _sun.light_energy
	return out


func _put(v: Dictionary) -> void:
	if _env != null and v.has("ambient"):
		_env.fog_enabled = bool(v.get("fog_on", _env.fog_enabled))
		_env.ambient_light_energy = float(v["ambient"])
		_env.tonemap_exposure = float(v["exposure"])
		_env.fog_density = float(v["fog"])
		_env.fog_light_color = v["fog_color"]
		_env.background_energy_multiplier = float(v["sky"])
	if _sun != null and v.has("sun"):
		_sun.light_energy = float(v["sun"])


## F : énergie assombrie, jamais sous le plancher de visibilité (ni au-dessus de la valeur de départ).
static func darkened(base: float, mult: float, floor_value: float) -> float:
	return minf(base, maxf(base * mult, floor_value))


## Relit les mutateurs du serveur et applique ou retire l'ambiance de nuit.
func refresh() -> void:
	var wanted: bool = forced or (_server != null and is_instance_valid(_server) and _server.has_method("mutator_hook") \
			and float(_server.call("mutator_hook", HOOK, 0.0)) > 0.0)
	if wanted == active:
		return
	active = wanted
	if active:
		_darken()
	else:
		_restore()


func _darken() -> void:
	var floor_value := float(_cfg.get("visibility_floor", 0.3))
	if _env != null:
		_base = {"fog_on": _env.fog_enabled, "ambient": _env.ambient_light_energy, "exposure": _env.tonemap_exposure,
			"fog": _env.fog_density, "fog_color": _env.fog_light_color, "sky": _env.background_energy_multiplier}
		_env.ambient_light_energy = darkened(float(_base["ambient"]), float(_cfg.get("ambient_mult", 0.45)), floor_value)
		_env.tonemap_exposure = float(_base["exposure"]) * float(_cfg.get("exposure_mult", 0.85))
		_env.fog_density = float(_base["fog"]) * float(_cfg.get("fog_density_mult", 2.0))
		if forced:
			# malédiction « Brouillard » : un vrai voile de brume en plus de la nuit (plancher pour une arène sans brume)
			_env.fog_enabled = true
			_env.fog_density = maxf(_env.fog_density * float(_cfg.get("curse_fog_mult", 3.0)),
				float(_cfg.get("curse_fog_min", 0.02)))
		_env.fog_light_color = (_base["fog_color"] as Color).darkened(float(_cfg.get("fog_darken", 0.45)))
		_env.background_energy_multiplier = float(_cfg.get("sky_mult", 0.15))
	if _sun != null:
		_base["sun"] = _sun.light_energy
		_sun.light_energy = float(_base["sun"]) * float(_cfg.get("sun_mult", 0.25))
	for e in get_tree().get_nodes_in_group("enemy"):
		_on_enemy_spawned(e as Node3D)
	# Halo froid autour de chaque héros : le sol proche et les télégraphes restent lisibles
	for h in get_tree().get_nodes_in_group("player"):
		if h is Node3D and not h.has_node(HERO_LIGHT_NAME):
			var halo := OmniLight3D.new()
			halo.name = HERO_LIGHT_NAME
			halo.light_color = Color(0.72, 0.84, 1.0)
			halo.light_energy = float(_cfg.get("hero_glow_energy", 1.4))
			halo.omni_range = float(_cfg.get("hero_glow_range", 9.0))
			halo.shadow_enabled = false
			halo.position = Vector3(0.0, 2.2, 0.0)
			h.add_child(halo)
			_hero_lights.append(halo)


func _restore() -> void:
	if _env != null and _base.has("ambient"):
		_env.ambient_light_energy = float(_base["ambient"])
		_env.tonemap_exposure = float(_base["exposure"])
		_env.fog_density = float(_base["fog"])
		_env.fog_enabled = bool(_base.get("fog_on", _env.fog_enabled))
		_env.fog_light_color = _base["fog_color"]
		_env.background_energy_multiplier = float(_base["sky"])
	if _sun != null and _base.has("sun"):
		_sun.light_energy = float(_base["sun"])
	for light: OmniLight3D in _lights + _hero_lights:
		if is_instance_valid(light):
			light.queue_free()
	_lights.clear()
	_hero_lights.clear()


## Lueur d'un ennemi : couleur de son attaque (rouge corps à corps, vert acide tirs, orange explosions).
func _on_enemy_spawned(enemy: Node3D) -> void:
	if not active or enemy == null or not is_instance_valid(enemy) or enemy.has_node(LIGHT_NAME):
		return
	var light := OmniLight3D.new()
	light.name = LIGHT_NAME
	var color := Color(1.0, 0.2, 0.1)
	if _waves != null and _waves.has_method("_marker_color"):
		color = _waves.call("_marker_color", str(enemy.get("enemy_id")))
	light.light_color = Color(color.r, color.g, color.b)
	light.omni_range = float(_cfg.get("enemy_glow_range", 5.0))
	light.shadow_enabled = false
	light.position = Vector3(0.0, 1.2, 0.0)
	enemy.add_child(light)
	_lights.append(light)


func _process(_delta: float) -> void:
	if not active:
		return
	var idle := float(_cfg.get("enemy_glow_idle", 0.35))
	var peak := float(_cfg.get("enemy_glow_energy", 1.6))
	for i in range(_lights.size() - 1, -1, -1):
		var light := _lights[i]
		if not is_instance_valid(light):
			_lights.remove_at(i)
			continue
		var glow := clampf(float(light.get_parent().get("_glow")), 0.0, 1.0)
		light.light_energy = lerpf(idle * peak, peak, glow)
