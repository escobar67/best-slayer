extends Node
## Apparition « très grande Faille » (A2, choix de Juan David du 2026-12-10 : « une faille vraiment très grande »).
## Remplace la sortie de terre (boss_arrival.gd) pour un boss dont `bosses.json > <boss> > arrival > style` vaut
## "rift" (l'Astrarique).
##
## Déroulé (secondes depuis l'apparition, bloc `arrival` du boss) :
##   1. Plan sur un endroit vide : la caméra se tourne vers la place du boss ; l'air craque (`faille_fissure`), une
##      fissure violette court à la verticale (`crack_t`).
##   2. La Faille s'ouvre en grand (`open` [début, fin]) : vortex en couches de plusieurs fois la taille d'une Faille de
##      vague (`portal`, par-dessus `arena_waves.json > rift > look`), `faille_dechirure`, le sol tremble par à-coups
##      (`tremor_s`, de `tremor_min` à `tremor_max`).
##   3. Sortie (`emerge` [début, fin]) : éclat et gerbe, `faille_sortie`, le boss franchit la Faille et avance jusqu'à
##      sa place.
##   4. Cri (`roar_t`, `bos_astrarique_intro`) face au héros, secousse et coup de caméra ; la Faille se résorbe
##      (`close_t`, `faille_fermeture`) ; carte-titre et barre à `reveal_t`.
##
## Présentation seulement (ADR-0005) : le corps du boss est à sa place dès l'apparition (invulnérable en INTRO), seul
## le nœud visuel (Model) se déplace ; il retrouve son repère à la fin. La Faille est posée face au héros local
## (cadrage), jamais un état de partie. La caméra la vise (`focus_point`, lu par src/gameplay/camera/boss_focus.gd).

signal revealed

const FxPortal := preload("res://src/vfx/aaa/fx_portal.gd")
const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const GameData := preload("res://src/core/game_data.gd")
const INTRO_META := &"intro_focus"

var cfg := {}
var intro := 5.4
var t := 0.0
var done := false
var portal: Node3D
var _boss: Node3D
var _model: Node3D
var _world: Node
var _rest := Transform3D.IDENTITY
var _spot := Vector3.ZERO
var _away := Vector3.FORWARD
var _root: Node3D
var _cracked := false
var _tearing := false
var _emerged := false
var _roared := false
var _closed := false
var _revealed := false
var _tremor_left := 0.0


## Vrai si ce boss entre par une très grande Faille (`arrival.style` = "rift").
static func is_rift(boss_data: Dictionary) -> bool:
	var a: Variant = boss_data.get("arrival", {})
	return a is Dictionary and str((a as Dictionary).get("style", "")) == "rift"


## Moment (s après l'apparition) où la carte-titre s'affiche et la barre se remplit ; -1 hors Faille.
static func planned_reveal(boss: Node) -> float:
	if boss == null:
		return -1.0
	var data: Dictionary = boss.get("boss")
	if not is_rift(data):
		return -1.0
	return float((data["arrival"] as Dictionary).get("reveal_t", 3.7))


## Ouverture de la Faille à `time` s : 0 avant la fissure, une fente fine (`crack_open`) jusqu'au début de
## l'ouverture, puis montée en douceur jusqu'à 1 ; refermée de `close_t` à `close_t + close_s`. Pure.
static func opening(time: float, c: Dictionary) -> float:
	var crack := float(c.get("crack_t", 0.15))
	var o: Array = c.get("open", [0.6, 2.0])
	var close_t := float(c.get("close_t", 4.0))
	var close_s := maxf(float(c.get("close_s", 0.8)), 0.01)
	if time < crack:
		return 0.0
	var v := float(c.get("crack_open", 0.08))
	var a := float(o[0])
	var b := float(o[1])
	if time >= a:
		var u := clampf((time - a) / maxf(b - a, 0.01), 0.0, 1.0)
		v = lerpf(v, 1.0, u * u * (3.0 - 2.0 * u))
	if time >= close_t:
		v *= 1.0 - clampf((time - close_t) / close_s, 0.0, 1.0)
	return v


## Réglages du vortex géant : la Faille des vagues (`arena_waves.json > rift > look`) avec les clés de `portal`.
static func portal_cfg(c: Dictionary) -> Dictionary:
	var base: Dictionary = {}
	if GameData.get_state() != GameData.State.NOT_LOADED:
		var rl: Variant = (GameData.get_domain("arena_waves").get("rift", {}) as Dictionary).get("look", {})
		if rl is Dictionary:
			base = (rl as Dictionary).duplicate(true)
	var over: Variant = c.get("portal", {})
	if over is Dictionary:
		for k: String in over:
			if not k.begins_with("_"):
				base[k] = over[k]
	return base


## `model` : nœud visuel du boss (Model sous Body). `arrival` : `bosses.json > <boss> > arrival`.
func setup(boss: Node3D, model: Node3D, intro_s: float, arrival: Dictionary) -> void:
	cfg = arrival
	intro = maxf(intro_s, 0.5)
	_boss = boss
	_model = model
	_world = boss.get_parent()
	_rest = model.transform
	var parent := model.get_parent() as Node3D
	_spot = (parent.global_transform * _rest).origin
	_away = _side_away_from_hero()
	if _world != null and _world.is_inside_tree():
		_root = Node3D.new()
		_root.name = "FailleGeante"
		_world.add_child(_root)
		_root.global_transform = Transform3D(Basis.looking_at(-_away, Vector3.UP),
				_spot + _away * float(cfg.get("rift_back_m", 2.0)))
		var fx := FxPortal.new()
		fx.configure(portal_cfg(cfg), Color(str(cfg.get("color", "#a45cff"))), FxPortal.SHAPE_VORTEX)
		_root.add_child(fx)
		portal = fx
	boss.set_meta(INTRO_META, self)
	_apply()


func _process(delta: float) -> void:
	if done:
		return
	if not is_instance_valid(_boss) or bool(_boss.get("is_dead")):
		finish()   # boss retiré pendant l'entrée (Entraînement) : la Faille se résorbe
		return
	t += delta
	_beats(delta)
	if is_instance_valid(portal):
		portal.call("drive", opening(t, cfg), clampf(opening(t, cfg) * 1.4, 0.0, 1.0))
	_apply()
	if t >= intro:
		finish()


## Fin : le modèle retrouve son repère, visible ; la Faille se résorbe et se libère d'elle-même.
func finish() -> void:
	if done:
		return
	done = true
	if is_instance_valid(_model):
		_model.transform = _rest
		_model.visible = true
	if is_instance_valid(_boss) and _boss.has_meta(INTRO_META):
		_boss.remove_meta(INTRO_META)
	if is_instance_valid(portal):
		portal.call("collapse")
	if is_instance_valid(_root) and _root.is_inside_tree():
		_root.get_tree().create_timer(float(cfg.get("linger_s", 2.0))).timeout.connect(_root.queue_free)
	set_process(false)


func _exit_tree() -> void:
	if not done:
		finish()


## Point visé par la caméra : la Faille (l'endroit vide, puis la Faille ouverte), puis le boss qui en sort ; null au cri.
func focus_point() -> Variant:
	if done:
		return null
	var em: Array = cfg.get("emerge", [2.2, 3.4])
	if t < float(em[0]):
		return _spot + _away * float(cfg.get("rift_back_m", 2.0)) + Vector3.UP * float(cfg.get("rift_aim_up_m", 5.0))
	if t < float(cfg.get("roar_t", 3.5)) and is_instance_valid(_model):
		return _model.global_position + Vector3.UP * float(cfg.get("emerge_aim_up_m", 3.5))
	return null


## Hauteur (m) du sujet à cadrer : toute la Faille, puis le boss en pied ; -1 au cri (champ normal).
func focus_size_m() -> float:
	if done:
		return -1.0
	var em: Array = cfg.get("emerge", [2.2, 3.4])
	if t < float(em[0]):
		return float(cfg.get("frame_rift_m", 16.0))
	if t < float(cfg.get("roar_t", 3.5)):
		return float(cfg.get("frame_emerge_m", 11.0))
	return -1.0


## Clip voulu à cet instant : [nom, durée voulue (s), clé] (la clé change = on relance le clip).
func clip_request() -> Array:
	var em: Array = cfg.get("emerge", [2.2, 3.4])
	var roar := float(cfg.get("roar_t", 3.5))
	if t >= roar:
		return ["intro", maxf(intro - roar, 0.6), "cri"]
	if t >= float(em[0]):
		return ["move", maxf(float(em[1]) - float(em[0]), 0.4), "sortie"]
	return ["idle", 2.4, "attente"]


func _side_away_from_hero() -> Vector3:
	var fb := get_node_or_null(^"/root/Feedback")
	var hero: Node3D = fb.call("local_hero") if fb != null else null
	var d := Vector3.ZERO
	if hero != null and is_instance_valid(hero):
		d = _spot - hero.global_position
	d.y = 0.0
	if d.length() < 0.5:
		var deg := float(cfg.get("fallback_deg", 90.0))
		d = Vector3(cos(deg_to_rad(deg)), 0.0, sin(deg_to_rad(deg)))
	return d.normalized()


## Fissure, déchirure et grondement, sortie, cri, fermeture, carte-titre.
func _beats(delta: float) -> void:
	var o: Array = cfg.get("open", [0.6, 2.0])
	var em: Array = cfg.get("emerge", [2.2, 3.4])
	var at := _spot + _away * float(cfg.get("rift_back_m", 2.0)) + Vector3.UP * 4.0
	if not _cracked and t >= float(cfg.get("crack_t", 0.15)):
		_cracked = true
		Audio.play("faille_fissure", at)
		_shake(float(cfg.get("crack_shake", 0.15)), Vector3.ZERO, 0.0)
	if not _tearing and t >= float(o[0]):
		_tearing = true
		Audio.play("faille_dechirure", at)
	if _tearing and t < float(em[0]):
		_tremor_left -= delta
		if _tremor_left <= 0.0:
			_tremor_left = float(cfg.get("tremor_s", 0.32))
			var k := clampf((t - float(o[0])) / maxf(float(em[0]) - float(o[0]), 0.01), 0.0, 1.0)
			_shake(lerpf(float(cfg.get("tremor_min", 0.1)), float(cfg.get("tremor_max", 0.32)), k * k), Vector3.ZERO, 0.0)
			_dust(k)
	if not _emerged and t >= float(em[0]):
		_emerged = true
		Audio.play("faille_sortie", at)
		_shake(float(cfg.get("emerge_shake", 0.5)), at, float(cfg.get("emerge_kick_m", 0.25)))
		if is_instance_valid(portal):
			portal.call("burst", -_away)
	if not _roared and t >= float(cfg.get("roar_t", 3.5)):
		_roared = true
		Audio.play("bos_astrarique_intro", _spot)
		_shake(float(cfg.get("roar_shake", 0.6)), _spot, float(cfg.get("roar_kick_m", 0.3)))
	if not _closed and t >= float(cfg.get("close_t", 4.0)):
		_closed = true
		Audio.play("faille_fermeture", at)
	if not _revealed and t >= float(cfg.get("reveal_t", 3.7)):
		_revealed = true
		revealed.emit()


## Poussière et éclats soulevés au pied de la Faille pendant qu'elle s'ouvre (plus forts à mesure).
func _dust(k: float) -> void:
	if _world == null or not _world.is_inside_tree():
		return
	var dust := Color(str(cfg.get("dust_color", "#7C766C")))
	var stone := Color(str(cfg.get("debris_color", "#8E887E")))
	var base := _spot + _away * float(cfg.get("rift_back_m", 2.0))
	var side := _away.cross(Vector3.UP).normalized()
	for s: float in [-1.0, 1.0]:
		var p := base + side * s * float(cfg.get("dust_spread_m", 3.5)) * (0.5 + 0.5 * k) + Vector3.UP * 0.1
		FxBursts.emit(_world, FxBursts.SMOKE, p, (Vector3.UP + side * s * 0.4).normalized(), dust,
				roundi(float(cfg.get("tremor_dust", 4)) * (0.4 + k)), 0.9, 1.6, 1.4)
		FxBursts.emit(_world, FxBursts.DEBRIS, p, Vector3.UP, stone, roundi(float(cfg.get("tremor_debris", 5)) * (0.4 + k)),
				0.8, 1.0, 1.0)


## Place du modèle : caché dans la Faille, puis il en sort jusqu'à sa place, tourné vers l'arène ; tourné vers le héros
## (repère du corps) en `turn_s` au cri.
func _apply() -> void:
	if not is_instance_valid(_model):
		return
	var em: Array = cfg.get("emerge", [2.2, 3.4])
	var parent := _model.get_parent() as Node3D
	var rest_global := parent.global_transform * _rest
	var sc := rest_global.basis.get_scale()
	_model.visible = t >= float(em[0])
	var inside := _spot + _away * (float(cfg.get("rift_back_m", 2.0)) + float(cfg.get("inside_m", 2.5)))
	var u := clampf((t - float(em[0])) / maxf(float(em[1]) - float(em[0]), 0.01), 0.0, 1.0)
	var e := u * u * (3.0 - 2.0 * u)
	var heading := Basis.looking_at(-_away, Vector3.UP)
	var turn := clampf((t - float(em[1])) / maxf(float(cfg.get("turn_s", 0.4)), 0.01), 0.0, 1.0)
	var q := Quaternion(heading).slerp(Quaternion(rest_global.basis.orthonormalized()), turn)
	_model.global_transform = Transform3D(Basis(q).scaled(sc), inside.lerp(rest_global.origin, e))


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
