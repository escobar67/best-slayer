extends Node
## Apparition « porte de forge » (C2, choix de Juan David du 2026-12-10 : « je veux que sur la caméra on sente les
## vibrations des 3 coups donnés par le boss ; je veux qu'on sente que c'est vraiment un boss »). Remplace la sortie de
## terre (boss_arrival.gd) pour un boss dont `bosses.json > <boss> > arrival > style` vaut "door", quand l'arène a une
## porte (groupe « boss_door », src/levels/forge_door.gd). Sans porte : sortie de terre habituelle.
##
## Déroulé (secondes depuis l'apparition, `arrival` du boss) :
##   1. Trois coups de l'intérieur (`hits`) : le modèle, derrière la porte, arme et frappe du pilon ; à chaque coup le
##      fer bombe, la fente s'ouvre sur la forge, poussière et étincelles ; secousse et « kick » de caméra de plus en
##      plus forts, son `porte_coup_<n>`, grincement des gonds avant le dernier (`creak_t`).
##   2. Le dernier coup arrache la porte : `porte_arrachee`, battant qui tombe à plat (`fall_s` plus tard : choc,
##      poussière, `porte_chute`), la forge inonde la brèche.
##   3. Sortie (`walk`) : le modèle avance de la forge jusqu'à sa place, `steps` pas lourds (secousse et son à chacun).
##   4. Cri (`bos_contremaitre_intro`) face au héros ; la carte-titre et la barre viennent à `reveal_t`.
## Porte déjà enfoncée (deuxième venue dans la partie) : cri dans la brèche puis sortie (`broken`).
##
## Présentation seulement (ADR-0005) : le corps du boss est à sa place dès l'apparition (invulnérable en INTRO), seul
## le nœud visuel (Model) se déplace ; il retrouve son repère à la fin. La caméra vise la porte pendant les coups
## (`focus_point`, lu par src/gameplay/camera/boss_focus.gd).

signal revealed

const INTRO_META := &"intro_focus"

var cfg := {}
var intro := 7.0
var t := 0.0
var done := false
var door: Node3D
var _boss: Node3D
var _model: Node3D
var _rest := Transform3D.IDENTITY
var _broken_start := false
var _revealed := false
var _hit_i := 0
var _creaked := false
var _landed := false
var _step_i := 0
var _roared := false
var _start := Vector3.ZERO
var _walk_from := Vector3.ZERO
var _faced := false


## Porte de l'arène pour ce boss (null : pas d'entrée par la porte). `boss_data` = `bosses.json > <boss>`.
static func door_for(boss_data: Dictionary, tree: SceneTree) -> Node3D:
	var a: Variant = boss_data.get("arrival", {})
	if not (a is Dictionary) or str((a as Dictionary).get("style", "")) != "door" or tree == null:
		return null
	for d: Node in tree.get_nodes_in_group(&"boss_door"):
		if is_instance_valid(d) and d.is_inside_tree() and not d.is_queued_for_deletion():
			return d as Node3D
	return null


## Place du boss à la fin de sa sortie (devant la porte), ou null sans porte. Données d'arène statiques : même
## résultat sur chaque poste (déterminisme, coop).
static func exit_position(boss_data: Dictionary, tree: SceneTree) -> Variant:
	var d := door_for(boss_data, tree)
	if d == null:
		return null
	return d.call("exit_point", door_distance(d, boss_data["arrival"], "exit_m", 7.5))


## Distance `key` ("exit_m", "inside_m") : celle de l'arène si la porte en a une, sinon celle du boss.
static func door_distance(d: Node, arrival: Dictionary, key: String, fallback: float) -> float:
	var own := float(d.get(key))
	return own if own > 0.0 else float(arrival.get(key, fallback))


## Moment (s après l'apparition) où la carte-titre s'affiche et la barre se remplit ; -1 sans porte. Lu par le HUD au
## moment même de l'apparition.
static func planned_reveal(boss: Node) -> float:
	if boss == null or not boss.is_inside_tree():
		return -1.0
	var data: Dictionary = boss.get("boss")
	var d := door_for(data, boss.get_tree())
	if d == null:
		return -1.0
	var a: Dictionary = data["arrival"]
	if bool(d.get("broken")):
		return float((a.get("broken", {}) as Dictionary).get("reveal_t", 3.6))
	return float(a.get("reveal_t", 5.4))


## Part `u` (0 → 1) de la sortie à la marche : démarrage lourd, vitesse tenue, arrêt planté. Pure.
static func walk_ease(u: float) -> float:
	var x := clampf(u, 0.0, 1.0)
	return x * x * (3.0 - 2.0 * x) * 0.35 + x * 0.65


## `model` : nœud visuel du boss (Model sous Body). `p_door` : porte de l'arène (door_for).
func setup(boss: Node3D, model: Node3D, intro_s: float, arrival: Dictionary, p_door: Node3D) -> void:
	cfg = arrival
	intro = maxf(intro_s, 0.5)
	door = p_door
	_boss = boss
	_model = model
	_rest = model.transform
	_broken_start = bool(door.get("broken"))
	if _broken_start:
		door.call("show_broken")
	# Coups : assez loin derrière la porte pour que le poing et le pilon (×1,5) s'arrêtent sur le fer au lieu de le
	# traverser (`inside_m`, retour de Juan David du 2026-12-12) ; la sortie part de plus près (`walk_from_m`) : le
	# dernier coup l'emporte vers la brèche (voir _apply), la marche garde sa cadence.
	var inside := door_distance(door, cfg, "inside_m", 6.5)
	_start = door.call("inside_point", inside * (0.3 if _broken_start else 1.0))
	_walk_from = _start if _broken_start else door.call("inside_point", minf(float(cfg.get("walk_from_m", 3.0)), inside))
	boss.set_meta(INTRO_META, self)
	_apply()


func _process(delta: float) -> void:
	if done:
		return
	if not is_instance_valid(_boss) or bool(_boss.get("is_dead")) or not is_instance_valid(door):
		finish()   # boss retiré pendant l'entrée (Entraînement) : la séquence s'arrête, la porte reste telle quelle
		return
	t += delta
	if not _broken_start:
		_door_beats()
	var walk := _walk_window()
	_steps(walk)
	if not _roared and t >= walk.y:
		_roared = true
		Audio.play("bos_contremaitre_intro", _boss.global_position)
		_shake(float(cfg.get("roar_shake", 0.35)), Vector3.ZERO, 0.0)
		door.call("settle", float(cfg.get("settle_s", 1.8)))
	if not _revealed and t >= _reveal_t():
		_revealed = true
		revealed.emit()
	_apply()
	if t >= intro:
		finish()


## Fin : le modèle retrouve son repère (sous le corps), la porte reste ouverte.
func finish() -> void:
	if done:
		return
	done = true
	if is_instance_valid(_model):
		_model.transform = _rest
	if is_instance_valid(_boss) and _boss.has_meta(INTRO_META):
		_boss.remove_meta(INTRO_META)
	set_process(false)


func _exit_tree() -> void:
	if not done:
		finish()


## Point visé par la caméra : la porte pendant les coups, puis le modèle qui sort ; null ensuite (le boss lui-même).
func focus_point() -> Variant:
	if done or not is_instance_valid(door):
		return null
	var walk := _walk_window()
	if t < walk.x:
		return door.call("focus_point")
	if t < walk.y and is_instance_valid(_model):
		return _model.global_position + Vector3.UP * float(cfg.get("walk_aim_m", 3.5))   # il sort : on le suit
	return null


## Hauteur (m) du sujet à cadrer en gros plan : la porte pendant les coups et l'arrachement, le boss en pied pendant
## sa sortie, -1 ensuite (champ normal pour le cri et le combat).
func focus_size_m() -> float:
	var walk := _walk_window()
	if done or t >= walk.y:
		return -1.0
	if t >= walk.x:
		return float(cfg.get("walk_frame_m", 9.0))   # en pied pendant la sortie
	return float(cfg.get("frame_m", 11.0))


## Clip voulu à cet instant : [nom, durée voulue (s), clé] (la clé change = on relance le clip) ; [] = laisser faire.
func clip_request() -> Array:
	var walk := _walk_window()
	if t >= walk.y:
		return ["intro", maxf(intro - walk.y, 0.6), "cri"]
	if t >= walk.x:
		var cycles := maxf(float(cfg.get("steps", 4)) * 0.5, 1.0)
		return ["move", (walk.y - walk.x) / cycles, "marche"]
	if _broken_start:
		return ["idle", 2.4, "attente"]
	var lead := float(cfg.get("windup_s", 0.6))
	var hits: Array = cfg.get("hits", [])
	for i in hits.size():
		var ti := float((hits[i] as Array)[0])
		if t >= ti - lead and t < ti:
			return ["windup_pilon", lead, "prepa%d" % i]
		if t >= ti and t < ti + 0.6:
			return ["attack_pilon", 0.6, "coup%d" % i]
	return ["idle", 2.4, "attente"]


## Élan du dernier coup (0 → 1) : immobile derrière la porte jusqu'à l'arrachement `burst_t`, puis il avance vers la
## brèche, vite d'abord, et s'y trouve au début de la marche `walk_t`. Pure.
static func lunge_ease(t_s: float, burst_t: float, walk_t: float) -> float:
	if t_s <= burst_t:
		return 0.0
	var x := clampf((t_s - burst_t) / maxf(walk_t - burst_t, 0.01), 0.0, 1.0)
	return 1.0 - (1.0 - x) * (1.0 - x)


## Instant de l'arrachement (dernier coup) ; 0 si la porte est déjà enfoncée ou sans coups.
func _burst_t() -> float:
	var hits: Array = cfg.get("hits", [])
	if _broken_start or hits.is_empty():
		return 0.0
	return float((hits[hits.size() - 1] as Array)[0])


func _reveal_t() -> float:
	if _broken_start:
		return float((cfg.get("broken", {}) as Dictionary).get("reveal_t", 3.6))
	return float(cfg.get("reveal_t", 5.4))


func _walk_window() -> Vector2:
	var w: Array = (cfg.get("broken", {}) as Dictionary).get("walk", [0.8, 3.4]) if _broken_start \
			else cfg.get("walk", [3.2, 5.2])
	return Vector2(float(w[0]), float(w[1]))


## Coups, grincement, arrachement, chute du battant, au fil du temps.
func _door_beats() -> void:
	var hits: Array = cfg.get("hits", [])
	while _hit_i < hits.size() and t >= float((hits[_hit_i] as Array)[0]):
		var h: Array = hits[_hit_i]
		var at: Vector3 = door.call("focus_point")
		if _hit_i == hits.size() - 1:
			door.call("burst", float(cfg.get("fall_s", 0.7)))
			Audio.play("porte_arrachee", at)
		else:
			door.call("strike", _hit_i, float(h[1]), float(h[2]), float(h[3]), float(h[4]))
			Audio.play("porte_coup_%d" % (_hit_i + 1), at)
		_shake(float(h[5]), at, float(h[6]))
		_hit_i += 1
	if not _creaked and t >= float(cfg.get("creak_t", 2.35)):
		_creaked = true
		Audio.play("porte_grincement", door.call("focus_point"))
		_shake(0.08, Vector3.ZERO, 0.0)
	if hits.size() > 0 and not _landed and _hit_i >= hits.size() \
			and t >= float((hits[hits.size() - 1] as Array)[0]) + float(cfg.get("fall_s", 0.7)):
		_landed = true
		door.call("leaf_landed")
		Audio.play("porte_chute", door.call("exit_point", 3.0))
		_shake(float(cfg.get("fall_shake", 0.5)), door.call("exit_point", 3.0), 0.12)


## Pas lourds de la sortie : secousse et son à chacun.
func _steps(walk: Vector2) -> void:
	var n := int(cfg.get("steps", 4))
	if n <= 0 or t < walk.x:
		return
	while _step_i < n and t >= lerpf(walk.x, walk.y, float(_step_i + 1) / (n + 0.5)):
		_step_i += 1
		var p := _model.global_position if is_instance_valid(_model) else _boss.global_position
		Audio.play("bos_contremaitre_step", p)
		if _step_i == n:
			Audio.play("boss_slam", p)   # dernier pas, planté
		_shake(float(cfg.get("step_shake", 0.16)) * (1.6 if _step_i == n else 1.0), Vector3.ZERO, 0.0)


## Place du modèle : derrière la porte, puis le long de la sortie, face à l'arène ; il se tourne vers le héros (le
## repère du corps) en `turn_s` à l'arrêt.
func _apply() -> void:
	if not is_instance_valid(_model) or not is_instance_valid(_boss) or not is_instance_valid(door):
		return
	var walk := _walk_window()
	var parent := _model.get_parent() as Node3D
	var rest_global := parent.global_transform * _rest
	var fwd: Vector3 = door.call("forward")
	var out_basis := Basis.looking_at(fwd, Vector3.UP).scaled(rest_global.basis.get_scale())
	var u := clampf((t - walk.x) / maxf(walk.y - walk.x, 0.01), 0.0, 1.0)
	var from := _start.lerp(_walk_from, lunge_ease(t, _burst_t(), walk.x))
	var pos := from.lerp(rest_global.origin, walk_ease(u))
	pos.y = lerpf(from.y, rest_global.origin.y, clampf(u * 1.6 - 0.4, 0.0, 1.0))   # descend d'une galerie surélevée
	var turn := clampf((t - walk.y) / maxf(float(cfg.get("turn_s", 0.5)), 0.01), 0.0, 1.0)
	var b := out_basis
	if turn > 0.0:
		var q := Quaternion(out_basis.orthonormalized()).slerp(Quaternion(rest_global.basis.orthonormalized()), turn)
		b = Basis(q).scaled(rest_global.basis.get_scale())
	_model.global_transform = Transform3D(b, pos)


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
