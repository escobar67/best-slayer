extends Node
## Apparition « saut géant » (M2, choix de Juan David du 2026-12-10 : « il faut que la vibration de l'atterrissage
## secoue l'écran »). Remplace la sortie de terre (boss_arrival.gd) pour un boss dont
## `bosses.json > <boss> > arrival > style` vaut "leap" (la Mère-Crachat).
##
## Déroulé (secondes depuis l'apparition, bloc `arrival` du boss) :
##   1. Attente (`launch_t`) : la caméra se tourne vers le ciel au-dessus du point d'arrivée, côté opposé au héros.
##   2. Saut : le boss jaillit de derrière les murs (`launch_dist_m`, `launch_up_m`), décrit un arc (`apex_m`) et
##      retombe en `land_t` ; son `crachat_saut`, puis le sifflement `crachat_chute` qui enfle jusqu'à l'impact. Juste
##      avant le contact, le souffle chasse la poussière du sol (`gust_lead_s`).
##   3. Atterrissage : secousse maximale et coup de caméra (`land_shake`, `land_kick_m`), répliques (`aftershocks`),
##      onde d'air, gerbes de débris et de fumée, éclaboussures de bile (`slime_color`), éclair, le corps s'écrase
##      (`squash`) puis se redresse ; son `crachat_atterrissage`.
##   4. Cri (`roar_t`, `bos_mere_crachat_intro`) face au héros ; carte-titre et barre à `reveal_t`.
##
## Présentation seulement (ADR-0005) : le corps du boss est à sa place dès l'apparition (invulnérable en INTRO), seul
## le nœud visuel (Model) vole ; il retrouve son repère à la fin. Le côté d'où il vient dépend du héros local (cadrage),
## jamais de la simulation. La caméra suit le saut (`focus_point`, lu par src/gameplay/camera/boss_focus.gd).

signal revealed

const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const FxShock := preload("res://src/vfx/aaa/fx_shock.gd")
const INTRO_META := &"intro_focus"

var cfg := {}
var intro := 4.6
var t := 0.0
var done := false
var _boss: Node3D
var _model: Node3D
var _world: Node
var _rest := Transform3D.IDENTITY
var _landing := Vector3.ZERO
var _start := Vector3.ZERO
var _away := Vector3.FORWARD
var _launched := false
var _whistled := false
var _gusted := false
var _landed := false
var _after_i := 0
var _roared := false
var _revealed := false
var _light: OmniLight3D


## Vrai si ce boss entre par un saut géant (`arrival.style` = "leap").
static func is_leap(boss_data: Dictionary) -> bool:
	var a: Variant = boss_data.get("arrival", {})
	return a is Dictionary and str((a as Dictionary).get("style", "")) == "leap"


## Moment (s après l'apparition) où la carte-titre s'affiche et la barre se remplit ; -1 si le boss n'entre pas par
## un saut. Lu par le HUD au moment même de l'apparition.
static func planned_reveal(boss: Node) -> float:
	if boss == null:
		return -1.0
	var data: Dictionary = boss.get("boss")
	if not is_leap(data):
		return -1.0
	return float((data["arrival"] as Dictionary).get("reveal_t", 2.9))


## Position du saut à la part `u` (0 = départ, 1 = sol) : avance régulière, hauteur en parabole (chute libre) qui
## culmine à `apex_m` au-dessus de la droite départ → arrivée. Pure.
##   arc(Vector3(30, 9, 0), Vector3.ZERO, 22.0, 0.5) → Vector3(15, 26.5, 0)
static func arc(from: Vector3, to: Vector3, apex_m: float, u: float) -> Vector3:
	var x := clampf(u, 0.0, 1.0)
	return from.lerp(to, x) + Vector3.UP * apex_m * 4.0 * x * (1.0 - x)


## Écrasement du corps `s` secondes après le contact : 1 au choc, rebond amorti, 0 à `dur`. Pur.
static func squash(s: float, dur: float) -> float:
	if s < 0.0 or dur <= 0.0 or s >= dur:
		return 0.0
	var k := s / dur
	return cos(k * PI * 2.5) * (1.0 - k) * (1.0 - k)


## `model` : nœud visuel du boss (Model sous Body). `arrival` : `bosses.json > <boss> > arrival`.
func setup(boss: Node3D, model: Node3D, intro_s: float, arrival: Dictionary) -> void:
	cfg = arrival
	intro = maxf(intro_s, 0.5)
	_boss = boss
	_model = model
	_world = boss.get_parent()
	_rest = model.transform
	var parent := model.get_parent() as Node3D
	_landing = (parent.global_transform * _rest).origin
	_away = _side_away_from_hero()
	_start = _landing + _away * float(cfg.get("launch_dist_m", 30.0)) + Vector3.UP * float(cfg.get("launch_up_m", 9.0))
	boss.set_meta(INTRO_META, self)
	_apply()


func _process(delta: float) -> void:
	if done:
		return
	if not is_instance_valid(_boss) or bool(_boss.get("is_dead")):
		finish()   # boss retiré pendant l'entrée (Entraînement)
		return
	t += delta
	_beats()
	_apply()
	if t >= intro:
		finish()


## Fin : le modèle retrouve son repère (sous le corps), visible.
func finish() -> void:
	if done:
		return
	done = true
	if is_instance_valid(_model):
		_model.transform = _rest
		_model.visible = true
	if is_instance_valid(_boss) and _boss.has_meta(INTRO_META):
		_boss.remove_meta(INTRO_META)
	if is_instance_valid(_light):
		_light.queue_free()
	set_process(false)


func _exit_tree() -> void:
	if not done:
		finish()


## Point visé par la caméra : le ciel d'où il va surgir, puis le boss en vol, puis l'impact ; null ensuite.
func focus_point() -> Variant:
	if done:
		return null
	var launch := float(cfg.get("launch_t", 0.6))
	var land := float(cfg.get("land_t", 2.2))
	if t < launch:
		return _landing + _away * float(cfg.get("wait_aim_back_m", 8.0)) + Vector3.UP * float(cfg.get("wait_aim_up_m", 7.0))
	if t < land and is_instance_valid(_model):
		return _model.global_position + Vector3.UP * float(cfg.get("air_aim_up_m", 2.0))
	if t < land + float(cfg.get("land_frame_s", 0.7)):
		return _landing + Vector3.UP * float(cfg.get("land_aim_up_m", 3.0))
	return null


## Hauteur (m) du sujet à cadrer : large pendant l'attente, le boss en vol, serré sur l'impact ; -1 ensuite.
func focus_size_m() -> float:
	if done:
		return -1.0
	var launch := float(cfg.get("launch_t", 0.6))
	var land := float(cfg.get("land_t", 2.2))
	if t < launch:
		return float(cfg.get("frame_wait_m", 22.0))
	if t < land:
		return float(cfg.get("frame_air_m", 14.0))
	if t < land + float(cfg.get("land_frame_s", 0.7)):
		return float(cfg.get("frame_land_m", 10.0))
	return -1.0


## Clip voulu à cet instant : [nom, durée voulue (s), clé] (la clé change = on relance le clip).
func clip_request() -> Array:
	var launch := float(cfg.get("launch_t", 0.6))
	var land := float(cfg.get("land_t", 2.2))
	var roar := float(cfg.get("roar_t", 2.7))
	if t >= roar:
		return ["intro", maxf(intro - roar, 0.6), "cri"]
	if t >= land:
		return ["idle", 2.6, "pose"]
	if t >= launch:
		return ["hop", land - launch, "vol"]
	return ["idle", 2.6, "attente"]


func _side_away_from_hero() -> Vector3:
	var fb := get_node_or_null(^"/root/Feedback")
	var hero: Node3D = fb.call("local_hero") if fb != null else null
	var d := Vector3.ZERO
	if hero != null and is_instance_valid(hero):
		d = _landing - hero.global_position
	d.y = 0.0
	if d.length() < 0.5:
		var deg := float(cfg.get("fallback_deg", 90.0))
		d = Vector3(cos(deg_to_rad(deg)), 0.0, sin(deg_to_rad(deg)))
	return d.normalized()


## Départ, sifflement, souffle au sol, impact, répliques, cri, carte-titre.
func _beats() -> void:
	var launch := float(cfg.get("launch_t", 0.6))
	var land := float(cfg.get("land_t", 2.2))
	if not _launched and t >= launch:
		_launched = true
		Audio.play("crachat_saut", _start)
	if not _whistled and t >= land - float(cfg.get("whistle_lead_s", 1.5)):
		_whistled = true
		Audio.play("crachat_chute", _landing + Vector3.UP * 6.0)
	if not _gusted and t >= land - float(cfg.get("gust_lead_s", 0.2)):
		_gusted = true
		_gust()
	if not _landed and t >= land:
		_landed = true
		_impact()
	var shocks: Array = cfg.get("aftershocks", [])
	while _after_i < shocks.size() and t >= float((shocks[_after_i] as Array)[0]):
		_shake(float((shocks[_after_i] as Array)[1]), Vector3.ZERO, 0.0)
		_after_i += 1
	if not _roared and t >= float(cfg.get("roar_t", 2.7)):
		_roared = true
		Audio.play("bos_mere_crachat_intro", _landing)
		_shake(float(cfg.get("roar_shake", 0.3)), Vector3.ZERO, 0.0)
	if not _revealed and t >= float(cfg.get("reveal_t", 2.9)):
		_revealed = true
		revealed.emit()


## Le souffle de la masse qui arrive chasse la poussière du sol, en couronne.
func _gust() -> void:
	if _world == null or not _world.is_inside_tree():
		return
	var dust := Color(str(cfg.get("dust_color", "#7C766C")))
	for j in 8:
		var a := float(j) * TAU / 8.0
		var out := Vector3(cos(a), 0.0, sin(a))
		FxBursts.emit(_world, FxBursts.SMOKE, _landing + out * 2.5 + Vector3.UP * 0.1, (out + Vector3.UP * 0.15).normalized(),
				dust, int(cfg.get("gust_dust", 4)), 1.8, 1.2, 0.9)


## Contact : secousse et coup de caméra, son, onde d'air, débris, fumée, bile, éclair.
func _impact() -> void:
	Audio.play("crachat_atterrissage", _landing)
	_shake(float(cfg.get("land_shake", 1.0)), _landing, float(cfg.get("land_kick_m", 0.55)))
	if _world == null or not _world.is_inside_tree():
		return
	var stone := Color(str(cfg.get("debris_color", "#8E887E")))
	var dust := Color(str(cfg.get("dust_color", "#7C766C")))
	var slime := Color(str(cfg.get("slime_color", "#8BD62E")))
	FxShock.spawn(_world, _landing, float(cfg.get("shock_radius_m", 16.0)), float(cfg.get("shock_life_s", 0.9)), 2.0,
			dust, 0.16)
	for j in 8:
		var a := float(j) * TAU / 8.0 + 0.2
		var out := Vector3(cos(a), 0.0, sin(a))
		FxBursts.emit(_world, FxBursts.DEBRIS, _landing + out * 1.5 + Vector3.UP * 0.2, (Vector3.UP + out * 0.7).normalized(),
				stone, int(cfg.get("land_debris", 16)), 1.4, 1.6, 1.2)
		FxBursts.emit(_world, FxBursts.SMOKE, _landing + out * 2.2 + Vector3.UP * 0.15, (out + Vector3.UP * 0.25).normalized(),
				dust, int(cfg.get("land_dust", 10)), 2.0, 2.2, 2.0)
	for j in 4:
		var a := float(j) * TAU / 4.0 + 0.7
		var out := Vector3(cos(a), 0.0, sin(a))
		FxBursts.emit(_world, FxBursts.SPARKS, _landing + Vector3.UP * 1.2, (Vector3.UP * 0.8 + out).normalized(), slime,
				int(cfg.get("land_slime", 10)), 1.2, 1.4, 1.0, 30.0)
	_light = OmniLight3D.new()
	_light.light_color = Color(str(cfg.get("flash_color", "#FFD9A0")))
	_light.omni_range = float(cfg.get("flash_range_m", 14.0))
	_light.shadow_enabled = false
	_light.light_energy = float(cfg.get("flash_energy", 6.0))
	_world.add_child(_light)
	_light.global_position = _landing + Vector3.UP * 1.5
	var tw := _light.create_tween()
	tw.tween_property(_light, "light_energy", 0.0, float(cfg.get("flash_fade_s", 0.6))).set_ease(Tween.EASE_OUT)


## Place du modèle : caché avant le saut, sur l'arc pendant le vol (tourné vers où il va), écrasé à l'impact, puis
## tourné vers le héros (le repère du corps) en `turn_s`.
func _apply() -> void:
	if not is_instance_valid(_model):
		return
	var launch := float(cfg.get("launch_t", 0.6))
	var land := float(cfg.get("land_t", 2.2))
	var parent := _model.get_parent() as Node3D
	var rest_global := parent.global_transform * _rest
	var sc := rest_global.basis.get_scale()
	_model.visible = t >= launch
	var heading := Basis.looking_at(-_away, Vector3.UP)
	if t < land:
		var u := clampf((t - launch) / maxf(land - launch, 0.01), 0.0, 1.0)
		_model.global_transform = Transform3D(heading.scaled(sc), arc(_start, _landing, float(cfg.get("apex_m", 22.0)), u))
		return
	var e := squash(t - land, float(cfg.get("squash_s", 0.45))) * float(cfg.get("squash", 0.24))
	var turn := clampf((t - land - float(cfg.get("turn_delay_s", 0.25))) / maxf(float(cfg.get("turn_s", 0.5)), 0.01),
			0.0, 1.0)
	var q := Quaternion(heading).slerp(Quaternion(rest_global.basis.orthonormalized()), turn)
	var squashed := Vector3(sc.x * (1.0 + e * 0.5), sc.y * (1.0 - e), sc.z * (1.0 + e * 0.5))
	_model.global_transform = Transform3D(Basis(q).scaled(squashed), rest_global.origin)


## Secousse (trauma) et coup de caméra directionnel depuis `from` (rien si `kick_m` vaut 0).
func _shake(trauma: float, from: Vector3, kick_m: float) -> void:
	var fb := get_node_or_null(^"/root/Feedback")
	if fb == null:
		return
	fb.call("shake", trauma)
	if kick_m <= 0.0:
		return
	var hero: Node3D = fb.call("local_hero")
	if hero != null and hero.has_method("add_kick_m"):
		hero.call("add_kick_m", kick_m, hero.global_position - from)
