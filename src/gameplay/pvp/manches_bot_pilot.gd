extends RefCounted
## Pilote d'un bot des Manches de la Faille (GDD multijoueur-pvp.md D7) : relève l'état de la manche autour de SON
## héros, choisit un but (`choose`, fonction pure) et fabrique la trame d'entrées du tick, comme un joueur (aucun dégât
## direct : tout passe par `MatchServer.submit_input`). Déterministe : aucun hasard, cadences en ticks décalées par
## emplacement. Réglages : `pvp.json > modes.manches > bots`. Créé par `bot_driver.gd` quand la partie a un directeur
## des manches.
##
## Buts, par priorité : rentrer dans la Faille (hors du cercle) ; relever un allié à terre (aucun adversaire tout
## près) ; achever un adversaire à terre (aucun adversaire à moins de 3 m) ; prendre la Braise (prolongation, adversaire qui la prend, ou personne à moins de 8 m) ; frapper le Gardien
## (aucun adversaire à moins de 10 m) ; sinon le héros adverse le plus intéressant (proche et blessé).
##
## Exemple : var pilot := ManchesBotPilot.new(); var frame := pilot.next_frame(hero, server, director)

const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const Brain := preload("res://src/gameplay/pvp/pvp_bot_brain.gd")
const Rules := preload("res://src/gameplay/pvp/manches_rules.gd")
const GameData := preload("res://src/core/game_data.gd")

const GOAL_IDLE := "idle"
const GOAL_RIFT := "rift"
const GOAL_REVIVE := "revive"
const GOAL_EXECUTE := "execute"
const GOAL_BRAISE := "braise"
const GOAL_GARDIEN := "gardien"
const GOAL_DUEL := "duel"

## But en cours (lisible par les tests).
var goal := GOAL_IDLE
## Point visé (sol) et cible frappée (null : aucune).
var point := Vector3.ZERO
var target: Node3D

var _tick := 0
var _think_in := 0
var _yaw := 0.0
var _kit: Dictionary = {}
var _stuck_from := Vector3.ZERO
var _stuck_ticks := 0
var _unstick_ticks := 0
var _unstick_side := 1.0


## F-B1 — but du bot. `ctx` : {"me": Vector3, "hp": 0..1, "rift_radius", "margin", "lit": bool, "overtime": bool,
## "braise": état F-M2, "team", "enemies": [{"pos", "hp"}], "down_ally": Vector3 ou null, "gardien": Vector3 ou null}.
## Renvoie {"goal", "index" (adversaire visé, −1 sinon), "point"}.
static func choose(ctx: Dictionary, cfg: Dictionary) -> Dictionary:
	var me: Vector3 = ctx["me"]
	var radius := float(ctx.get("rift_radius", 18.0))
	var margin := float(cfg.get("rift_margin_m", 2.5))
	if Vector2(me.x, me.z).length() > maxf(radius - margin * 0.5, 0.5):
		return {"goal": GOAL_RIFT, "index": -1, "point": Vector3.ZERO}
	var enemies: Array = ctx.get("enemies", [])
	var nearest := INF
	var best := -1
	var best_score := INF
	for i in enemies.size():
		var e: Dictionary = enemies[i]
		var d := Brain.flat_distance(me, e["pos"])
		nearest = minf(nearest, d)
		var s := d + float(cfg.get("focus_low_hp", 1.5)) * 10.0 * float(e.get("hp", 1.0))
		if s < best_score:
			best_score = s
			best = i
	var down: Variant = ctx.get("down_ally")
	if down is Vector3 and nearest > 4.0:
		return {"goal": GOAL_REVIVE, "index": -1, "point": down}
	var foe_down: Variant = ctx.get("down_foe")
	if foe_down is Vector3 and nearest > 3.0:
		return {"goal": GOAL_EXECUTE, "index": -1, "point": foe_down}
	if bool(ctx.get("lit", false)):
		var b: Dictionary = ctx.get("braise", {})
		var theirs := str(b.get("team", "")) not in ["", str(ctx.get("team", ""))] and float(b.get("value", 0.0)) > 0.0
		if bool(ctx.get("overtime", false)) or theirs or nearest > 8.0 * float(cfg.get("braise_weight", 1.2)):
			return {"goal": GOAL_BRAISE, "index": best if nearest < 3.0 else -1, "point": Vector3.ZERO}
	var g: Variant = ctx.get("gardien")
	if g is Vector3 and nearest > 10.0:
		return {"goal": GOAL_GARDIEN, "index": -1, "point": g}
	if best >= 0:
		return {"goal": GOAL_DUEL, "index": best, "point": (enemies[best] as Dictionary)["pos"]}
	return {"goal": GOAL_IDLE, "index": -1, "point": Vector3.ZERO}


## Trame du tick pour `hero`. Hors du combat d'une manche, héros mort ou partie finie : trame immobile.
func next_frame(hero: Node3D, server: Node, director: Node) -> RefCounted:
	_tick += 1
	var cfg: Dictionary = (director.get("cfg") as Dictionary).get("bots", {})
	if cfg.is_empty() or bool(hero.get("_dead")) or bool(director.get("finished")) or not bool(director.call("fighting")):
		goal = GOAL_IDLE
		target = null
		_think_in = 0
		return InputFrame.make(0, Vector2.ZERO, _yaw, 0)
	var slot := int(hero.get("slot"))
	var pos := hero.global_position
	var combat: Dictionary = cfg.get("combat", {})
	_think_in -= 1
	if _think_in <= 0 or (target != null and (not is_instance_valid(target) or _is_dead(target))):
		_think_in = _ticks(float(cfg.get("think_every_s", 0.25)))
		_think(hero, server, director, cfg)
	var aim := point
	var reach := 0.0
	var has_target := is_instance_valid(target) and not _is_dead(target)
	if has_target:
		aim = target.global_position if goal in [GOAL_DUEL, GOAL_GARDIEN] else aim
		reach = _range(hero, "attack", combat) + 0.6
	var dist := Brain.flat_distance(pos, aim)
	var stop := 0.8 if goal in [GOAL_REVIVE, GOAL_BRAISE, GOAL_EXECUTE] else reach * float(combat.get("range_share", 0.8))
	var dir := Vector2.ZERO
	if dist > maxf(stop, 0.4):
		var to := Vector2(aim.x - pos.x, aim.z - pos.z)
		dir = to.normalized() if to.length() > 0.001 else Vector2.ZERO
	var in_reach := has_target and Brain.flat_distance(pos, target.global_position) <= reach
	dir = _unstick(pos, dir, cfg, in_reach or goal in [GOAL_REVIVE, GOAL_BRAISE, GOAL_EXECUTE] and dist <= 1.2)
	var buttons := 0
	if has_target and Brain.flat_distance(pos, target.global_position) <= reach * 2.0:
		_yaw = Brain.yaw_to(pos, target.global_position, _yaw)
	elif dir.length() > 0.001:
		_yaw = atan2(-dir.x, -dir.y)
	if in_reach:
		if _every(float(combat.get("attack_every_s", 0.3)), slot):
			buttons |= InputFrame.ATTACK
		if _every(float(combat.get("skill_every_s", 4.0)), slot):
			buttons |= InputFrame.SKILL
		if goal == GOAL_DUEL and _every(float(combat.get("ultimate_every_s", 7.0)), slot):
			buttons |= InputFrame.ULTIMATE
	elif dir.length() > 0.001 and dist >= float(combat.get("dash_gap", 8.0)) \
			and _every(float(combat.get("dash_every_s", 3.0)), slot):
		buttons |= InputFrame.DASH
	return InputFrame.make(0, Brain.move_for(dir, _yaw), _yaw, buttons)


func _think(hero: Node3D, server: Node, director: Node, cfg: Dictionary) -> void:
	var team := str(hero.get("pvp_team"))
	var foes: Array = director.call("team_heroes", Rules.other(team), true)
	var enemies: Array = []
	for f: Node3D in foes:
		enemies.append({"pos": f.global_position, "hp": _hp_ratio(f)})
	var down: Variant = null
	if server.has_method("downed"):
		for d: Dictionary in server.call("downed"):
			var h: Node = server.call("hero_in_slot", int(d.get("slot", 0)))
			if h != null and str(h.get("pvp_team")) == team and h != hero and float(d.get("revive", 0.0)) >= 0.0 \
					and _has_stele(server, int(d.get("slot", 0))):
				down = d.get("pos")
	var foe_down: Variant = null
	if director.has_method("downed_state"):
		for d: Dictionary in director.call("downed_state"):
			if str(d.get("team", "")) != team:
				foe_down = d.get("pos")
	var g: Node = director.get("gardien")
	var ctx := {"down_foe": foe_down, "me": hero.global_position, "hp": _hp_ratio(hero), "rift_radius": float(director.get("rift_radius")),
		"lit": bool(director.get("_lit")), "overtime": bool(director.get("overtime")), "braise": director.get("braise"),
		"team": team, "enemies": enemies, "down_ally": down,
		"gardien": (g as Node3D).global_position if g != null and is_instance_valid(g) and not _is_dead(g) else null}
	var c := choose(ctx, cfg)
	goal = str(c["goal"])
	point = c["point"]
	target = null
	if int(c["index"]) >= 0:
		target = foes[int(c["index"])]
	elif goal == GOAL_GARDIEN:
		target = g as Node3D


## Vrai si l'emplacement `slot` a une stèle de relèvement active (sinon, inutile d'y aller).
func _has_stele(server: Node, slot: int) -> bool:
	var downs: Variant = server.get("_downs")
	if not (downs is Dictionary) or not (downs as Dictionary).has(slot):
		return false
	return not (((downs as Dictionary)[slot] as Dictionary).get("revive", {}) as Dictionary).is_empty()


func _ticks(seconds: float) -> int:
	return maxi(int(round(seconds * float(Engine.physics_ticks_per_second))), 1)


func _every(seconds: float, slot: int) -> bool:
	return (_tick + slot * 7) % _ticks(seconds) == 0


func _is_dead(node: Object) -> bool:
	return node.get("is_dead") == true or node.get("_dead") == true or (node is Node and (node as Node).is_queued_for_deletion())


func _hp_ratio(n: Node) -> float:
	var top := float(n.get("max_health")) if n.get("max_health") != null else 0.0
	return clampf(float(n.get("health")) / top, 0.0, 1.0) if top > 0.0 else 0.0


func _range(hero: Node, part: String, combat: Dictionary) -> float:
	if _kit.is_empty():
		_kit = GameData.get_domain("hero_" + str(hero.get("hero_id")))
	return float((_kit.get(part, {}) as Dictionary).get("range", combat.get("default_range", 2.4)))


## Blocage : sans avancer de `move.stuck_dist` m en `move.stuck_s` s, il se décale de côté `move.unstick_s` s.
func _unstick(pos: Vector3, dir: Vector2, cfg: Dictionary, settled: bool) -> Vector2:
	var mv: Dictionary = cfg.get("move", {})
	if settled or dir.length() < 0.001:
		_unstick_ticks = 0
		_stuck_ticks = 0
		_stuck_from = pos
		return dir
	if _unstick_ticks > 0:
		_unstick_ticks -= 1
		_stuck_from = pos
		return (dir.rotated(PI * 0.5 * _unstick_side) + dir * 0.3).normalized()
	_stuck_ticks += 1
	if _stuck_ticks >= _ticks(float(mv.get("stuck_s", 0.8))):
		if Brain.flat_distance(pos, _stuck_from) < float(mv.get("stuck_dist", 0.4)):
			_unstick_ticks = _ticks(float(mv.get("unstick_s", 0.5)))
			_unstick_side = -_unstick_side
		_stuck_ticks = 0
		_stuck_from = pos
	return dir
