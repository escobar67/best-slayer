extends Node
## Arrivée d'un boss (demande de Juan David du 2026-12-04 : « pas juste un spawn random […] un temps d'apparition avec
## une animation, un tremblement, un son, une barre de vie qui se remplit »). Présentation seulement (ADR-0005) : la
## simulation ne change pas, le boss reste dans son état INTRO (invulnérable) pendant `bosses.json > intro_time`.
## Déroulé, en part de intro_time (réglages `feedback.json > boss_arrival`) :
##   1. Grondement : le sol tremble par à-coups de plus en plus forts, poussière et éclats autour du point d'arrivée,
##      braises à la couleur du boss, lueur qui monte du sol ; son `boss_arrival_rumble`.
##   2. Sortie de terre : le modèle remonte du sol (il était enfoui de `depth_per_scale` × son échelle), de plus en
##      plus vite.
##   3. Impact (`reveal_share`) : onde d'air, gerbe de débris et de fumée, éclair de lumière, petit bond du modèle,
##      son `boss_slam`. Le HUD montre la carte-titre au même instant et la barre se remplit (hud_boss_show.gd).
## Posé par boss_model.gd sous le modèle ; ne lit que le boss, ne décide rien. Le hasard des positions est fixe
## (angle d'or), jamais un flux de hasard de jeu.

const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const FxShock := preload("res://src/vfx/aaa/fx_shock.gd")

const GOLDEN := 2.39996

signal revealed

var cfg := {}
var intro := 2.0
var accent := Color("#E0331F")
var t := 0.0
var depth := 0.0
var done := false
var _model: Node3D
var _base_y := 0.0
var _center := Vector3.ZERO
var _world: Node
var _light: OmniLight3D
var _pulse_left := 0.0
var _pulse_i := 0
var _revealed := false


## Moment de l'impact (s après l'apparition).
static func reveal_time(intro_s: float, c: Dictionary) -> float:
	return maxf(intro_s, 0.0) * clampf(float(c.get("reveal_share", 0.6)), 0.0, 1.0)


## Part sortie du modèle à `time` s (0 = enfoui, 1 = à sa place) : immobile jusqu'à `rise_start`, puis montée qui
## accélère (t²) jusqu'à l'impact.
static func rise(time: float, intro_s: float, c: Dictionary) -> float:
	var t0 := maxf(intro_s, 0.0) * float(c.get("rise_start", 0.2))
	var t1 := reveal_time(intro_s, c)
	if time >= t1 or t1 <= t0:
		return 1.0 if time >= t1 else 0.0
	var s := clampf((time - t0) / (t1 - t0), 0.0, 1.0)
	return s * s


## Secousse d'un à-coup du grondement à `time` s : monte de rumble_min à rumble_max jusqu'à l'impact, 0 ensuite.
static func rumble(time: float, intro_s: float, c: Dictionary) -> float:
	var t1 := reveal_time(intro_s, c)
	if time >= t1 or t1 <= 0.0:
		return 0.0
	var k := clampf(time / t1, 0.0, 1.0)
	return lerpf(float(c.get("rumble_min", 0.1)), float(c.get("rumble_max", 0.35)), k * k)


## Hauteur du petit bond après l'impact (m), en part de `hop_m`.
static func hop(time: float, intro_s: float, c: Dictionary) -> float:
	var t1 := reveal_time(intro_s, c)
	var d := float(c.get("hop_s", 0.35))
	if time < t1 or d <= 0.0 or time > t1 + d:
		return 0.0
	return sin(PI * (time - t1) / d)


## `model` : nœud visuel du boss (Model sous Body) ; `scale_m` : son échelle. Le boss doit être dans le monde.
func setup(boss: Node3D, model: Node3D, scale_m: float, intro_s: float, c: Dictionary, color: Color) -> void:
	cfg = c
	intro = maxf(intro_s, 0.1)
	accent = color
	_model = model
	_base_y = model.position.y
	depth = float(cfg.get("depth_per_scale", 2.2)) * maxf(scale_m, 0.1)
	_center = Vector3(boss.global_position.x, 0.0, boss.global_position.z)
	_world = boss.get_parent()
	_apply()
	Audio.play("boss_arrival_rumble", _center)
	if _world != null:
		_light = OmniLight3D.new()
		_light.light_color = accent.lerp(Color.WHITE, 0.25)
		_light.omni_range = float(cfg.get("light_range_m", 9.0))
		_light.light_energy = 0.0
		_light.shadow_enabled = false
		_world.add_child(_light)
		_light.global_position = _center + Vector3.UP * 0.4


func _process(delta: float) -> void:
	if done:
		return
	t += delta
	var t1 := reveal_time(intro, cfg)
	if not _revealed and t >= t1:
		_reveal()
	elif not _revealed:
		_pulse_left -= delta
		if _pulse_left <= 0.0:
			_pulse_left = float(cfg.get("pulse_s", 0.32))
			_pulse()
		if _light:
			_light.light_energy = float(cfg.get("light_energy", 2.5)) * clampf(t / t1, 0.0, 1.0)
	_apply()
	if _revealed and t >= t1 + float(cfg.get("light_fade_s", 0.8)) and t >= t1 + float(cfg.get("hop_s", 0.35)):
		finish()


## Fin immédiate (mort pendant l'entrée, boss déjà en combat, nœud retiré) : modèle à sa place, lumière retirée.
func finish() -> void:
	done = true
	if is_instance_valid(_model):
		_model.position.y = _base_y
	if is_instance_valid(_light):
		_light.queue_free()
	set_process(false)


func _exit_tree() -> void:
	if not done:
		finish()


func _apply() -> void:
	if not is_instance_valid(_model):
		return
	var r := rise(t, intro, cfg)
	_model.position.y = _base_y - depth * (1.0 - r) + float(cfg.get("hop_m", 0.5)) * hop(t, intro, cfg)


## Un à-coup du grondement : secousse, poussière et éclats sur un cercle autour du point d'arrivée, braises.
func _pulse() -> void:
	var fb := get_node_or_null(^"/root/Feedback")
	if fb != null:
		fb.call("shake", rumble(t, intro, cfg))
	if _world == null or not _world.is_inside_tree():
		return
	var k := clampf(t / reveal_time(intro, cfg), 0.2, 1.0)
	var ring := float(cfg.get("ring_m", 2.6))
	var stone := Color(str(cfg.get("debris_color", "#8E887E")))
	var dust := Color(str(cfg.get("dust_color", "#7C766C")))
	for j in 2:
		var a := float(_pulse_i * 2 + j) * GOLDEN
		var p := _center + Vector3(cos(a), 0.05, sin(a)) * ring * (0.6 + 0.4 * k)
		FxBursts.emit(_world, FxBursts.DEBRIS, p, Vector3.UP, stone, roundi(float(cfg.get("pulse_debris", 6)) * k), 0.6)
		FxBursts.emit(_world, FxBursts.SMOKE, p, Vector3.UP, dust, roundi(float(cfg.get("pulse_dust", 3)) * k), 0.6,
				1.2, 1.2)
	FxBursts.emit(_world, FxBursts.EMBERS, _center + Vector3.UP * 0.2, Vector3.UP, accent,
			roundi(float(cfg.get("pulse_embers", 8)) * k), 1.4, 1.0, 1.4, 35.0)
	_pulse_i += 1


## L'impact : onde d'air, débris, fumée, éclair de lumière, son.
func _reveal() -> void:
	_revealed = true
	revealed.emit()
	Audio.play("boss_slam", _center)
	if _world == null or not _world.is_inside_tree():
		return
	var stone := Color(str(cfg.get("debris_color", "#8E887E")))
	var dust := Color(str(cfg.get("dust_color", "#7C766C")))
	FxShock.spawn(_world, _center, float(cfg.get("shock_radius_m", 10.0)), float(cfg.get("shock_life_s", 0.7)), 1.6,
			dust, 0.12)
	for j in 6:
		var a := float(j) * TAU / 6.0
		var out := Vector3(cos(a), 0.0, sin(a))
		FxBursts.emit(_world, FxBursts.DEBRIS, _center + out * 1.2 + Vector3.UP * 0.2, (Vector3.UP + out * 0.6).normalized(),
				stone, int(cfg.get("reveal_debris", 14)), 1.1, 1.5, 1.1)
		FxBursts.emit(_world, FxBursts.SMOKE, _center + out * 1.6 + Vector3.UP * 0.1, (out + Vector3.UP * 0.3).normalized(),
				dust, int(cfg.get("reveal_dust", 8)), 1.6, 1.8, 1.6)
	FxBursts.emit(_world, FxBursts.EMBERS, _center + Vector3.UP * 1.0, Vector3.UP, accent,
			int(cfg.get("reveal_embers", 20)), 2.2, 1.3, 1.6, 80.0)
	if is_instance_valid(_light):
		_light.light_energy = float(cfg.get("light_flash", 9.0))
		var tw := _light.create_tween()
		tw.tween_property(_light, "light_energy", 0.0, float(cfg.get("light_fade_s", 0.8))).set_ease(Tween.EASE_OUT)
