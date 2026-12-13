extends "res://src/gameplay/bosses/boss_base.gd"
## L'Astrarique, rencontre de la Cour des Astres Morts (GDD Boss scriptés, refonte 2026-11-18) : « le ciel a ses
## horaires ». Fermée, elle n'encaisse qu'une petite part des dégâts (`guard > closed_damage_mult`, ×0,1 ; demande de
## Juan David du 2026-12-10, elle était intouchable et rien ne le montrait) ; elle s'ouvre pendant la récupération qui
## suit chaque attaque (longue après l'Alignement et le Cadran) et pendant l'Étourdi : c'est là qu'on la frappe.
## L'état fermé se voit sur elle (coque violette, `boss_guard_shell.gd`) et sur la barre de vie du HUD.
##  - Orbites (`orbits`) : des anneaux d'orbes-lunes tournent autour d'elle, avec des trous où se glisser.
##  - Pendule (`pendulum`) : un poids d'astéroïde balaie des lignes successives passant par un héros.
##  - Alignement (`alignment`) : trois marques s'alignent, puis un rayon traverse toute la droite.
##  - Cadran (`dial`) : le sol est découpé en quartiers ; un sur deux détone, puis les autres.
## Toutes les valeurs viennent de `bosses.json > astrarique`.

const BossZones := preload("res://src/gameplay/bosses/boss_zones.gd")
const BossGuard := preload("res://src/gameplay/bosses/boss_guard.gd")
const BossGuardShell := preload("res://src/gameplay/bosses/boss_guard_shell.gd")
const VIOLET := Color(0.63, 0.23, 1.0, 0.28)

var _marks: Array = []
var _time := 0.0
# Orbites
var _center := Vector3.ZERO
var _orbs: Array = []          # {"node", "ring": index, "index": place sur l'anneau}
var _orb_hits := {}
# Pendule
var _lines: Array = []         # {"from", "dir", "at": instant de frappe, "mark"}
var _lines_made := 0
var _weight: Node3D
# Alignement
var _axis_from := Vector3.ZERO
var _axis_dir := Vector3.FORWARD
var _beam_hit := {}
# Cadran
var _dial_start := 0.0
var _dial_stage := 0


## Vrai tant qu'elle est fermée (hors récupération et Étourdi) : coups réduits, coque et barre « PROTÉGÉE ».
func is_guard_closed() -> bool:
	return BossGuard.is_closed(state)


## Fermée : dégâts ×`guard > closed_damage_mult` (après l'Étourdi ×1,25 de la base, qui l'ouvre de toute façon).
func incoming_multiplier(packet: RefCounted) -> float:
	return super.incoming_multiplier(packet) * BossGuard.damage_mult(is_guard_closed(), boss.get("guard", {}))


func _boss_setup() -> void:
	var shell := BossGuardShell.new()
	add_child(shell)
	shell.setup(self, boss.get("guard", {}))


func _rings() -> Array:
	var rings: Array = (_attack_cfg.get("rings", []) as Array).duplicate()
	if phase >= 2 and _attack_cfg.has("ring_phase2"):
		rings.append(_attack_cfg["ring_phase2"])
	return rings


func _on_windup_start(attack_id: String) -> void:
	BossZones.free_marks(_marks)
	var rng := Rng.stream("boss")
	_center = Vector3(global_position.x, 0.0, global_position.z)
	var target := _player.global_position if has_target() else _center + forward() * 6.0
	target.y = 0.0
	match attack_id:
		"orbits":
			for ring: Dictionary in _rings():
				var r := float(ring.get("radius", 5.0))
				_marks.append(BossZones.mark_sector(get_parent(), _center, 0.0, TAU, r - 0.25, r + 0.25, VIOLET))
		"pendulum":
			_lines.clear()
			_lines_made = 0
			_add_line(target, -_windup, 0.0)
		"alignment":
			var a := rng.range_f(0.0, TAU)
			_axis_dir = Vector3(cos(a), 0.0, sin(a))
			_axis_from = target - _axis_dir * float(_attack_cfg.get("length", 30.0)) * 0.5
			var count := int(_attack_cfg.get("marks", 3))
			for i in count:
				var at := target + _axis_dir * float(_attack_cfg.get("mark_gap", 6.0)) * (float(i) - float(count - 1) * 0.5)
				var mark := BossZones.mark_sector(get_parent(), at, 0.0, TAU, 0.0, float(_attack_cfg.get("mark_radius", 1.2)),
						Color(VIOLET, 0.7))
				mark.visible = false
				_marks.append(mark)
			var line := BossZones.mark_corridor(get_parent(), _axis_from, _axis_dir, float(_attack_cfg.get("length", 30.0)),
					float(_attack_cfg.get("width", 2.2)), Color(VIOLET, 0.5))
			line.visible = false
			_marks.append(line)
		"dial":
			_dial_start = rng.range_f(0.0, TAU)
			_dial_stage = 0
			_show_dial(0)


func _windup_visual(t: float, delta: float, to_player: Vector3) -> void:
	face(to_player, delta)
	match _attack:
		"alignment":
			var count := _marks.size() - 1
			for i in count:   # les marques s'allument une à une, puis la droite se dessine
				(_marks[i] as Node3D).visible = t >= float(i) / float(count + 1)
				BossZones.set_progress(_marks[i], t)
			(_marks[count] as Node3D).visible = t >= 0.6
			BossZones.set_progress(_marks[count], (t - 0.6) / 0.4)
		"pendulum":
			_fade_lines()
		_:
			for mark: MeshInstance3D in _marks:
				BossZones.set_progress(mark, t)


func _on_release(attack_id: String) -> bool:
	_time = 0.0
	match attack_id:
		"orbits":
			BossZones.free_marks(_marks)
			_orb_hits.clear()
			var rings := _rings()
			for r in rings.size():
				var ring: Dictionary = rings[r]
				for i in range(int(ring.get("gaps", 2)), int(ring.get("count", 6))):
					var ball := SphereMesh.new()
					ball.radius = float(_attack_cfg.get("orb_radius", 0.7))
					ball.height = ball.radius * 2.0
					var node := BossZones.primitive(ball, Color(0.73, 0.39, 1.0), 2.5)
					get_parent().add_child(node)
					_orbs.append({"node": node, "ring": r, "index": i})
			_place_orbs()
		"pendulum":
			_spawn_weight()
		"alignment":
			BossZones.free_marks(_marks)
			_beam_hit.clear()
			_marks.append(BossZones.mark_corridor(get_parent(), _axis_from, _axis_dir, float(_attack_cfg.get("length", 30.0)),
					float(_attack_cfg.get("width", 2.2)), Color(0.82, 0.55, 1.0, 0.85)))
			BossZones.set_progress(_marks[-1], 1.0)   # faisceau actif : zone pleine
			BossImpactFx.feel(get_parent(), global_position, boss_id, "alignment")
		"dial":
			_detonate(0)
			_dial_stage = 1
			_show_dial(1)
	return true


func _active_tick(delta: float) -> Vector3:
	_time += delta
	match _attack:
		"orbits":
			_place_orbs()
			_orbs_damage(delta)
			if _time >= float(_attack_cfg.get("duration", 5.0)):
				_clear_orbs()
				finish_active()
		"pendulum":
			_tick_pendulum()
		"alignment":
			for hero: Node3D in living_heroes():
				if not _beam_hit.has(hero.get_instance_id()) and BossZones.in_corridor(hero.global_position, _axis_from,
						_axis_dir, float(_attack_cfg.get("length", 30.0)), float(_attack_cfg.get("width", 2.2)) * 0.5):
					_beam_hit[hero.get_instance_id()] = true
					Combat.hit(hero, boss_damage(float(_attack_cfg.get("damage", 26.0))), _axis_from,
							float(_attack_cfg.get("knockback", 6.0)), enemy_opts({"type": "faille", "area": true, "tag": "alignment"}))
			if _time >= float(_attack_cfg.get("beam_time", 0.6)):
				BossZones.free_marks(_marks)
				finish_active()
		"dial":
			var wait := maxf(float(_attack_cfg.get("second_delay", 0.8)), float(GameData.get_domain("bosses").get("min_telegraph", 0.5)))
			for mark: MeshInstance3D in _marks:
				BossZones.set_progress(mark, _time / wait)
			if _time >= wait:
				_detonate(1)
				BossZones.free_marks(_marks)
				finish_active()
	return Vector3.ZERO


func _cleanup_effects() -> void:
	BossZones.free_marks(_marks)
	_clear_orbs()
	for line: Dictionary in _lines:
		if is_instance_valid(line.get("mark")):
			(line["mark"] as Node).queue_free()
	_lines.clear()
	if is_instance_valid(_weight):
		_weight.queue_free()
	_weight = null


# --- Orbites ------------------------------------------------------------------------------------------

func _place_orbs() -> void:
	var rings := _rings()
	for orb: Dictionary in _orbs:
		var ring: Dictionary = rings[int(orb["ring"])]
		var at := BossZones.orbit_point(_center, float(ring.get("radius", 5.0)), int(orb["index"]),
				int(ring.get("count", 6)), deg_to_rad(float(ring.get("speed_deg", 60.0))) * _time)
		(orb["node"] as Node3D).global_position = at + Vector3(0.0, float(_attack_cfg.get("orb_height", 1.0)), 0.0)


func _orbs_damage(delta: float) -> void:
	for id: int in _orb_hits.keys():
		_orb_hits[id] = float(_orb_hits[id]) - delta
	var reach := float(_attack_cfg.get("orb_radius", 0.7)) + float(_attack_cfg.get("hero_radius", 0.5))
	for hero: Node3D in living_heroes():
		if float(_orb_hits.get(hero.get_instance_id(), 0.0)) > 0.0:
			continue
		for orb: Dictionary in _orbs:
			var at: Vector3 = (orb["node"] as Node3D).global_position
			if Vector2(at.x - hero.global_position.x, at.z - hero.global_position.z).length() <= reach:
				if Combat.hit(hero, boss_damage(float(_attack_cfg.get("damage", 12.0))), at, float(_attack_cfg.get("knockback", 4.0)),
						enemy_opts({"type": "faille", "tag": "orbit"})) > 0:
					_orb_hits[hero.get_instance_id()] = float(_attack_cfg.get("hit_cooldown", 0.8))
				break


func _clear_orbs() -> void:
	for orb: Dictionary in _orbs:
		if is_instance_valid(orb["node"]):
			(orb["node"] as Node).queue_free()
	_orbs.clear()


# --- Pendule ------------------------------------------------------------------------------------------

## Annonce une ligne passant par `through` à l'instant `made` de l'horloge du Pendule ; elle frappe à l'instant `at`.
func _add_line(through: Vector3, made: float, at: float) -> void:
	var a := Rng.stream("boss").range_f(0.0, TAU)
	var dir := Vector3(cos(a), 0.0, sin(a))
	var from := through - dir * float(_attack_cfg.get("length", 24.0)) * 0.5
	_lines.append({"from": from, "dir": dir, "at": at, "made": made,
			"mark": BossZones.mark_corridor(get_parent(), from, dir, float(_attack_cfg.get("length", 24.0)),
			float(_attack_cfg.get("width", 2.5)), VIOLET)})
	_lines_made += 1


## Horloge du Pendule : négative pendant la préparation, 0 au premier coup.
func _line_clock() -> float:
	return _state_time - _windup if state == State.WINDUP else _time


func _fade_lines() -> void:
	for line: Dictionary in _lines:
		var span := maxf(float(line["at"]) - float(line["made"]), 0.01)
		BossZones.set_progress(line["mark"], (_line_clock() - float(line["made"])) / span)


func _tick_pendulum() -> void:
	var total := int(_attack_cfg.get("lines_phase2" if phase >= 2 else "lines", 3))
	var telegraph := maxf(float(_attack_cfg.get("line_telegraph", 0.7)), float(GameData.get_domain("bosses").get("min_telegraph", 0.5)))
	# Ligne suivante : annoncée sur la position actuelle d'un héros, décalée de `gap`
	if _lines_made < total and _time >= float(_lines_made - 1) * float(_attack_cfg.get("gap", 0.5)) and has_target():
		_add_line(Vector3(_player.global_position.x, 0.0, _player.global_position.z), _time, _time + telegraph)
	_fade_lines()
	for line: Dictionary in _lines.duplicate():
		if _time < float(line["at"]):
			continue
		for hero: Node3D in living_heroes():
			if BossZones.in_corridor(hero.global_position, line["from"], line["dir"], float(_attack_cfg.get("length", 24.0)),
					float(_attack_cfg.get("width", 2.5)) * 0.5):
				Combat.hit(hero, boss_damage(float(_attack_cfg.get("damage", 20.0))), line["from"],
						float(_attack_cfg.get("knockback", 10.0)), enemy_opts({"type": "faille", "area": true, "tag": "pendulum"}))
		_swing(line["from"], line["dir"])
		(line["mark"] as Node).queue_free()
		_lines.erase(line)
	# Plus personne à viser (héros à terre) : on n'attend pas, elle se rouvrirait trop tard
	var no_target := not has_target() and _lines.is_empty()
	if _lines.is_empty() and (_lines_made >= total or no_target):
		# Le poids finit son dernier balayage avant de disparaître (il n'est plus suivi : pas de double libération)
		if is_instance_valid(_weight):
			var leave := _weight.create_tween()   # porté par le poids : survit à la mort du boss
			leave.tween_interval(float(_attack_cfg.get("swing_time", 0.25)) + 0.05)
			leave.tween_callback(_weight.queue_free)
		_weight = null
		finish_active()


func _spawn_weight() -> void:
	_weight = BossZones.prop(boss, "weight", func() -> Node3D:
		var ball := SphereMesh.new()
		ball.radius = 1.1
		ball.height = 2.2
		return BossZones.primitive(ball, Color(0.16, 0.15, 0.2)))
	get_parent().add_child(_weight)
	_weight.visible = false


## Le poids traverse la ligne d'un bout à l'autre (visuel local).
func _swing(from: Vector3, dir: Vector3) -> void:
	if not is_instance_valid(_weight):
		return
	var length := float(_attack_cfg.get("length", 24.0))
	_weight.visible = true
	_weight.global_position = from + Vector3(0.0, 1.2, 0.0)
	var tween := _weight.create_tween()
	tween.tween_property(_weight, "global_position", from + dir * length + Vector3(0.0, 1.2, 0.0),
			float(_attack_cfg.get("swing_time", 0.25)))
	BossImpactFx.feel(get_parent(), from + dir * length * 0.5, boss_id, "pendulum")


# --- Cadran -------------------------------------------------------------------------------------------

func _sector_count() -> int:
	return int(_attack_cfg.get("sectors_phase2" if phase >= 2 else "sectors", 4))


## Vrai si le secteur `index` appartient au groupe `stage` (0 : allumés en premier, 1 : les autres).
func _in_stage(index: int, stage: int) -> bool:
	return BossZones.dial_first(_sector_count()).has(index) == (stage == 0)


func _show_dial(stage: int) -> void:
	BossZones.free_marks(_marks)
	var count := _sector_count()
	var width := TAU / float(count)
	for i in count:
		if _in_stage(i, stage):
			_marks.append(BossZones.mark_sector(get_parent(), _center, _dial_start + width * float(i), width, 0.0,
					float(_attack_cfg.get("radius", 14.0)), VIOLET))


func _detonate(stage: int) -> void:
	var count := _sector_count()
	var width := TAU / float(count)
	for hero: Node3D in living_heroes():
		for i in count:
			if _in_stage(i, stage) and BossZones.in_sector(hero.global_position, _center, _dial_start + width * float(i),
					width, float(_attack_cfg.get("radius", 14.0))):
				Combat.hit(hero, boss_damage(float(_attack_cfg.get("damage", 24.0))), _center,
						float(_attack_cfg.get("knockback", 8.0)), enemy_opts({"type": "faille", "area": true, "tag": "dial"}))
				break
	# Seuls les secteurs qui frappent détonent (audit des ondes 2026-12-13 P0-2 : la flaque violette de 14 m couvrait
	# tout l'écran, on ne voyait plus le couloir sûr) ; un seul son et une seule secousse par détonation
	var first := true
	for i in count:
		if _in_stage(i, stage):
			BossImpactFx.sector(get_parent(), _center, _dial_start + width * float(i), width,
					float(_attack_cfg.get("radius", 14.0)), boss_id, "dial", first)
			first = false
