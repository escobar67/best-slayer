extends RefCounted
## Pilote d'un bot du Débordement (plan PvP lot 7) : relève l'état de la partie autour de SON héros, demande un but au
## cerveau (`pvp_bot_brain.gd`, fonctions pures) et fabrique la trame d'entrées du tick : se tourner vers la cible,
## marcher jusqu'à portée en contournant les obstacles, frapper, lancer compétence et ultime. Aucun dégât direct :
## tout passe par les trames du héros (`MatchServer.submit_input`), comme pour un joueur.
## Déterministe : aucun hasard ; les cadences se comptent en ticks, décalées par emplacement.
## Réglages : `pvp.json > modes.debordement > bots`. Créé par `bot_driver.gd` quand la partie a un directeur de Débordement.
##
## Exemple : var pilot := PvpBotPilot.new(); var frame := pilot.next_frame(hero, server, director)

const GameData := preload("res://src/core/game_data.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const Brain := preload("res://src/gameplay/pvp/pvp_bot_brain.gd")
const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")

## But en cours (`Brain.DEFEND`, `INVADE`, `BOSS`, `RETREAT`) : lisible par les tests et les outils de mise au point.
var goal := Brain.DEFEND
## Cible en cours (monstre, héros adverse, boss ou Fanal) ; null : rien à frapper.
var target: Node3D
## Dernier état relevé pour le cerveau (mise au point).
var last_ctx := {}
## Nombre de réflexions faites (`_think`) : la cadence `think_every_s` se vérifie dessus.
var thinks := 0

var _tick := 0
var _think_in := 0
var _yaw := 0.0
var _obstacles: Array = []
## Données du héros piloté (`heroes/<id>.json`), lues une fois.
var _kit: Dictionary = {}
var _stuck_from := Vector3.ZERO
var _stuck_ticks := 0
var _unstick_ticks := 0
var _unstick_side := 1.0
## Rayon (m) de la cible en cours, lu sur sa forme de collision à la prise de cible.
var _target_radius := 0.0
var _radius_of: Node3D
## Monstres de sa moitié à moins de `combat.ultimate_radius` m, comptés à la dernière réflexion.
var _monsters_near := 0
var _ally_home := {}
## Dernier héros adverse à l'avoir blessé, et le tick du coup (riposte au boss).
var _attacker: Node3D
var _attacker_tick := -1000000
var _riposte_ticks := 0
var _riposte_cooldown_ticks := 0


## Trame du tick pour `hero` : fonction de l'état de la partie seul (`server` = MatchServer, `director` = directeur du
## Débordement). Héros mort, partie décidée ou sans réglages : trame immobile.
func next_frame(hero: Node3D, server: Node, director: Node) -> RefCounted:
	_tick += 1
	var deb: Dictionary = director.get("deb")
	var cfg: Dictionary = deb.get("bots", {})
	if cfg.is_empty() or bool(hero.get("_dead")) or bool(director.get("finished")):
		# mort (ou partie finie) : on repart de zéro. Sans cela, un bot tué en invasion repartait envahir dès sa
		# réapparition par la branche « maintien » du cerveau, sans revérifier ni ses PV ni le temps de Brèche
		goal = Brain.DEFEND
		target = null
		_attacker = null
		_think_in = 0
		return InputFrame.make(0, Vector2.ZERO, _yaw, 0)
	var layout: Dictionary = director.get("layout")
	if _obstacles.is_empty():
		_obstacles = Brain.obstacles(GameData.get_domain("arena_debordement"))
	var team := str(hero.get("pvp_team"))
	var slot := int(hero.get("slot"))
	var pos := hero.global_position
	var mv: Dictionary = cfg.get("move", {})
	var combat: Dictionary = cfg.get("combat", {})
	_riposte_ticks = _ticks(float((cfg.get("boss", {}) as Dictionary).get("riposte_s", 4.0)))
	_riposte_cooldown_ticks = _ticks(float((cfg.get("boss", {}) as Dictionary).get("riposte_cooldown_s", 8.0)))
	_think_in -= 1
	# réflexion à la cadence `think_every_s` ; tout de suite seulement si la cible qu'on AVAIT vient de disparaître
	var lost := target != null and (not is_instance_valid(target) or _is_dead(target))
	if _think_in <= 0 or lost:
		_think_in = _ticks(float(cfg.get("think_every_s", 0.25)))
		_think(hero, server, director, cfg, layout, team)
	# Point visé : la cible, sinon le poste de garde devant le Fanal
	var aim_at := _guard_point(team, slot, layout, cfg)
	var reach := 0.0
	var has_target := is_instance_valid(target) and goal != Brain.RETREAT
	var engage := float(mv.get("waypoint_reach", 1.5))
	if has_target:
		aim_at = target.global_position
		# portée comptée du centre du bot au BORD de la cible : le Contremaître (capsule de 2,55 m) ne se laisse pas
		# approcher à moins de son rayon, une portée de mêlée de centre à centre ne l'atteignait jamais
		reach = _attack_range(hero, cfg) + _radius(target, layout)
		engage = _attack_range(hero, cfg) * float(combat.get("range_share", 0.8)) + _radius(target, layout)
	var dist := Brain.flat_distance(pos, aim_at)
	var in_reach := has_target and dist <= reach
	var buttons := 0
	var dir := Vector2.ZERO
	var waypoint := aim_at
	if dist > engage:
		waypoint = Brain.next_waypoint(pos, aim_at, layout, cfg)
		dir = Brain.steer(pos, waypoint, _obstacles, float(mv.get("avoid_margin", 1.0)))
	# au contact de sa cible, un bot qui n'avance plus n'est pas « bloqué » : il frappe
	dir = _unstick(pos, dir, cfg, in_reach)
	if _unstick_ticks > 0 and _unstick_ticks == _ticks(float(mv.get("unstick_s", 0.5))):
		buttons |= InputFrame.JUMP
	# Orientation : vers la cible dès qu'elle est à portée de vue de combat, sinon dans le sens de la marche
	if has_target and dist <= reach * float(combat.get("face_range_mult", 2.0)):
		_yaw = Brain.yaw_to(pos, aim_at, _yaw)
	elif dir.length() > 0.001:
		_yaw = atan2(-dir.x, -dir.y)
	elif not has_target:
		_yaw = Rules.facing_wall_yaw(team)
	if in_reach:
		if _every(float(combat.get("attack_every_s", 0.3)), slot):
			buttons |= InputFrame.ATTACK
		if dist <= _skill_range(hero, cfg) + _radius(target, layout) and _every(float(combat.get("skill_every_s", 4.0)), slot):
			buttons |= InputFrame.SKILL
		if _ultimate_worth(combat) and _every(float(combat.get("ultimate_every_s", 6.0)), slot):
			buttons |= InputFrame.ULTIMATE
	elif dir.length() > 0.001 and Brain.flat_distance(pos, waypoint) >= float(combat.get("dash_gap", 9.0)) \
			and _every(float(combat.get("dash_every_s", 3.0)), slot):
		buttons |= InputFrame.DASH   # longue course (retour à la maison, cible lointaine) : dash dans le sens de la marche
	return InputFrame.make(0, Brain.move_for(dir, _yaw), _yaw, buttons)


## Un coup vient de blesser le héros piloté (`bot_driver.gd`, signal `damage_taken`) : `source` est noté s'il s'agit
## d'un héros (riposte au boss pendant `boss.riposte_s`). Les coups reçus pendant la riposte et les
## `boss.riposte_cooldown_s` s qui suivent n'en rouvrent pas une : sinon deux bots qui se rendent coup pour coup
## s'oublient dans la fosse et plus personne ne frappe le boss.
func note_hit(source: Object) -> void:
	if not (source is Node3D) or not is_instance_valid(source) or source.get("pvp_team") == null:
		return
	if _tick - _attacker_tick <= _riposte_ticks + _riposte_cooldown_ticks:
		return
	_attacker = source as Node3D
	_attacker_tick = _tick


# --- Réflexion -----------------------------------------------------------------------------------

func _think(hero: Node3D, server: Node, director: Node, cfg: Dictionary, layout: Dictionary, team: String) -> void:
	thinks += 1
	var pos := hero.global_position
	var enemy_team := Rules.other(team)
	var breach := bool(director.call("breach_open"))
	var centre: Node = director.get("centre_boss")
	var boss: Node3D = centre.get("boss") as Node3D if is_instance_valid(centre) and bool(centre.call("alive")) else null
	var mates := _team(server, team)
	var bots := mates.filter(func(h: Node) -> bool: return h.has_node("BotDriver"))
	var ally_home_now := false
	var escort := false
	var ally_target := -1
	for h: Node3D in mates:
		if h == hero or bool(h.get("_dead")):
			continue
		var zone := Rules.zone_of(h.global_position, layout)
		if zone == team:
			ally_home_now = true
		if not h.has_node("BotDriver") and zone == "centre" and boss != null:
			escort = true   # l'allié humain est dans la fosse avec le boss
		var mate_pilot: Variant = h.get_node("BotDriver").get("pvp_pilot") if h.has_node("BotDriver") else null
		if mate_pilot != null and is_instance_valid(mate_pilot.get("target")):
			ally_target = int((mate_pilot.get("target") as Object).get_instance_id())
	var enemy_ratio := 0.0
	for h: Node3D in _team(server, enemy_team):
		if not bool(h.get("_dead")):
			enemy_ratio = maxf(enemy_ratio, _hp_ratio(h))
	var in_home := Rules.zone_of(pos, layout) == team
	last_ctx = {
		"hp_ratio": _hp_ratio(hero),
		"in_home": in_home,
		"home_dist": 0.0 if in_home else Brain.flat_distance(pos, _guard_point(team, int(hero.get("slot")), layout, cfg)),
		"pressure": float(director.call("pressure", team)),
		"breach_open": breach,
		"breach_left_s": float(director.call("breach_seconds_left")) if breach else 0.0,
		"boss_active": boss != null,
		# sentinelle : le bot du plus petit emplacement d'une équipe de plusieurs bots ne quitte jamais sa moitié
		"anchor": bots.size() >= 2 and bots[0] == hero,
		# temporisé : un allié qui longe le mur ou la fosse ne fait pas basculer le bot entre deux buts
		"ally_home": Brain.held_flag(_ally_home, ally_home_now, _tick,
			_ticks(float((cfg.get("move", {}) as Dictionary).get("ally_home_hold_s", 1.5)))),
		"solo": mates.size() <= 1,
		"escort_boss": escort,
		"enemy_hp_ratio": enemy_ratio,
		"prev_goal": goal,
	}
	goal = Brain.decide(last_ctx, cfg)
	var prev_id := int(target.get_instance_id()) if is_instance_valid(target) else -1
	target = null
	match goal:
		Brain.BOSS:
			target = _boss_target(hero, boss, cfg, enemy_team)
		Brain.INVADE:
			target = _invade_target(hero, server, director, cfg, layout, enemy_team)
		Brain.DEFEND:
			target = _defend_target(hero, server, director, cfg, layout, team, prev_id, ally_target)


## Au boss : le boss, sauf si un héros adverse vient de frapper le bot (dans les `boss.riposte_s` s) et se tient à moins
## de `boss.riposte_radius` m : on lui rend ses coups.
func _boss_target(hero: Node3D, boss: Node3D, cfg: Dictionary, enemy_team: String) -> Node3D:
	var bo: Dictionary = cfg.get("boss", {})
	if is_instance_valid(_attacker) and not _is_dead(_attacker) and str(_attacker.get("pvp_team")) == enemy_team \
			and not _hidden(_attacker, hero) \
			and _tick - _attacker_tick <= _riposte_ticks \
			and Brain.flat_distance(_attacker.global_position, hero.global_position) <= float(bo.get("riposte_radius", 8.0)):
		return _attacker
	return boss


## Monstre (ou héros envahisseur) à tuer dans sa moitié : `Brain.pick_monster`.
func _defend_target(hero: Node3D, server: Node, director: Node, cfg: Dictionary, layout: Dictionary, team: String,
		prev_id: int, ally_target: int) -> Node3D:
	var nodes: Array[Node3D] = []
	var list: Array = []
	var deb: Dictionary = director.get("deb")
	var near := float((cfg.get("combat", {}) as Dictionary).get("ultimate_radius", 5.0))
	_monsters_near = 0
	for e: Node in hero.get_tree().get_nodes_in_group("enemy"):
		if not (e is Node3D) or str(e.get_meta("pvp_zone", "")) != team or e.is_in_group("boss") or _is_dead(e):
			continue
		nodes.append(e)
		var at := (e as Node3D).global_position
		list.append({"id": e.get_instance_id(), "pos": at, "type": str(e.get("enemy_id")),
			"weight": Rules.overflow_weight(e.get("is_elite") == true, bool(e.get_meta("pvp_miniboss", false)), deb)})
		if Brain.flat_distance(at, hero.global_position) <= near:
			_monsters_near += 1
	if bool(director.call("breach_open")):
		for h: Node3D in _team(server, Rules.other(team)):
			if not bool(h.get("_dead")) and Rules.zone_of(h.global_position, layout) == team and not _hidden(h, hero):
				nodes.append(h)
				list.append({"id": h.get_instance_id(), "pos": h.global_position, "type": "hero", "weight": 1.0})
	var i := Brain.pick_monster(list, Rules.fanal_pos(team, layout), hero.global_position, prev_id, cfg, ally_target)
	return nodes[i] if i >= 0 else null


## Cible d'une invasion : le héros adverse vivant le plus proche dans sa moitié à moins de `invade.chase_radius` m,
## sinon le Fanal adverse.
func _invade_target(hero: Node3D, server: Node, director: Node, cfg: Dictionary, layout: Dictionary,
		enemy_team: String) -> Node3D:
	var radius := float((cfg.get("invade", {}) as Dictionary).get("chase_radius", 12.0))
	var best: Node3D = director.call("fanal", enemy_team) as Node3D
	var best_d := radius
	for h: Node3D in _team(server, enemy_team):
		if bool(h.get("_dead")) or Rules.zone_of(h.global_position, layout) != enemy_team or _hidden(h, hero):
			continue
		var d := Brain.flat_distance(h.global_position, hero.global_position)
		if d < best_d:
			best_d = d
			best = h
	return best


## Héros de `team`, triés par emplacement (ordre stable).
func _team(server: Node, team: String) -> Array:
	var out: Array = (server.call("heroes") as Array).filter(func(h: Node) -> bool:
		return is_instance_valid(h) and str(h.get("pvp_team")) == team)
	out.sort_custom(func(a: Node, b: Node) -> bool: return int(a.get("slot")) < int(b.get("slot")))
	return out


# --- Outils --------------------------------------------------------------------------------------

## P-Furtif : un héros adverse furtif à plus de `reveal_radius_m` m n'est pas une cible pour le bot.
func _hidden(foe: Node, me: Node) -> bool:
	return foe.has_method("hidden_from") and bool(foe.call("hidden_from", me))


func _ticks(seconds: float) -> int:
	return maxi(int(round(seconds * float(Engine.physics_ticks_per_second))), 1)


## Vrai une fois toutes les `seconds` s, décalé par emplacement (les bots n'appuient pas tous au même tick).
func _every(seconds: float, slot: int) -> bool:
	var n := _ticks(seconds)
	return (_tick + slot * 7) % n == 0


func _is_dead(node: Object) -> bool:
	# `get` rend null pour une propriété absente (héros : `_dead` ; monstres, boss : `is_dead` ; Fanal : `is_dead`)
	return node.get("is_dead") == true or node.get("_dead") == true or (node is Node and (node as Node).is_queued_for_deletion())


func _hp_ratio(hero: Node) -> float:
	var max_hp := float(hero.get("max_health")) if hero.get("max_health") != null else 0.0
	return clampf(float(hero.get("health")) / max_hp, 0.0, 1.0) if max_hp > 0.0 else 0.0


## L'ultime n'est lancé que s'il en vaut la peine : sur le boss, sur un héros adverse, ou avec au moins
## `combat.ultimate_min_monsters` monstres à `combat.ultimate_radius` m (jamais sur un Faucheur isolé).
func _ultimate_worth(combat: Dictionary) -> bool:
	if not is_instance_valid(target):
		return false
	if target.is_in_group("boss") or target.get("pvp_team") != null and not target.is_in_group("pvp_fanal"):
		return true
	return _monsters_near >= int(combat.get("ultimate_min_monsters", 3))


## Poste de garde : devant son Fanal (`move.guard_dist` m vers le mur), un couloir z par emplacement.
func _guard_point(team: String, slot: int, layout: Dictionary, cfg: Dictionary) -> Vector3:
	var mv: Dictionary = cfg.get("move", {})
	var f := Rules.fanal_pos(team, layout)
	var lane := float(mv.get("guard_spread", 3.0)) * (1.0 if slot % 4 >= 2 else -1.0)
	return Vector3(f.x - Rules.side(team) * float(mv.get("guard_dist", 7.0)), 0.0, lane)


## Portée de l'attaque de base du héros (`heroes/<id>.json > attack.range`), `combat.default_range` à défaut.
func _attack_range(hero: Node, cfg: Dictionary) -> float:
	return _kit_range(hero, "attack", cfg)


func _skill_range(hero: Node, cfg: Dictionary) -> float:
	return _kit_range(hero, "skill", cfg)


func _kit_range(hero: Node, part: String, cfg: Dictionary) -> float:
	if _kit.is_empty():
		_kit = GameData.get_domain("hero_" + str(hero.get("hero_id")))
	return float((_kit.get(part, {}) as Dictionary).get("range", (cfg.get("combat", {}) as Dictionary).get("default_range", 2.4)))


## Rayon (m) de `node` ajouté à la portée, lu une fois par cible : le Fanal vaut `fanal_radius` ; sinon le rayon de
## la première forme de collision du corps (capsule, sphère, cylindre ; demi-grand côté d'une boîte) × son échelle.
## Contremaître : 2,55 m ; Fissureur : 0,75 m ; une Élite agrandie compte son échelle.
func _radius(node: Node3D, layout: Dictionary) -> float:
	if node == _radius_of:
		return _target_radius
	_radius_of = node
	_target_radius = body_radius(node, float(layout.get("fanal_radius", 3.4)))
	return _target_radius


## Voir `_radius`. Fonction sans état (testable) : `fanal_radius` sert pour un Fanal.
static func body_radius(node: Node3D, fanal_radius: float) -> float:
	if node.is_in_group("pvp_fanal"):
		return fanal_radius
	for child: Node in node.get_children():
		var cs := child as CollisionShape3D
		if cs == null or cs.shape == null or cs.disabled:
			continue
		var scale := maxf(absf(cs.global_basis.get_scale().x), absf(cs.global_basis.get_scale().z)) if cs.is_inside_tree() \
			else maxf(absf(cs.scale.x), absf(cs.scale.z))
		var shape := cs.shape
		if shape is CapsuleShape3D:
			return (shape as CapsuleShape3D).radius * scale
		if shape is SphereShape3D:
			return (shape as SphereShape3D).radius * scale
		if shape is CylinderShape3D:
			return (shape as CylinderShape3D).radius * scale
		if shape is BoxShape3D:
			return maxf((shape as BoxShape3D).size.x, (shape as BoxShape3D).size.z) * 0.5 * scale
	return 0.0


## Blocage : si le bot voulait avancer et n'a pas bougé de `move.stuck_dist` m en `move.stuck_s` s, il saute et se
## décale de côté pendant `move.unstick_s` s (côté alterné à chaque blocage). `in_reach` : au contact de sa cible, il
## n'est jamais tenu pour bloqué.
func _unstick(pos: Vector3, dir: Vector2, cfg: Dictionary, in_reach := false) -> Vector2:
	var mv: Dictionary = cfg.get("move", {})
	if in_reach:
		_unstick_ticks = 0
		_stuck_ticks = 0
		_stuck_from = pos
		return dir
	if _unstick_ticks > 0:
		_unstick_ticks -= 1
		_stuck_from = pos
		_stuck_ticks = 0
		return (dir.rotated(PI * 0.5 * _unstick_side) + dir * 0.3).normalized() if dir.length() > 0.001 else dir
	if dir.length() < 0.001:
		_stuck_ticks = 0
		_stuck_from = pos
		return dir
	_stuck_ticks += 1
	if _stuck_ticks >= _ticks(float(mv.get("stuck_s", 0.8))):
		if Brain.flat_distance(pos, _stuck_from) < float(mv.get("stuck_dist", 0.4)):
			_unstick_ticks = _ticks(float(mv.get("unstick_s", 0.5)))
			_unstick_side = -_unstick_side
		_stuck_ticks = 0
		_stuck_from = pos
	return dir
