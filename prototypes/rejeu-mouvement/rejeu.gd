extends SceneTree
# PROTOTYPE - NOT FOR PRODUCTION
# Essai E18a (plan multijoueur J2) : peut-on rejouer 10 trames du mouvement d'un héros pour corriger sa position ?
# Lancé dans le VRAI projet (Jolt, 60 Hz) : godot --headless --path . -s prototypes/rejeu-mouvement/rejeu.gd
# Arène d'essai : sol, 4 murs, 6 caisses basses (0,6 m), 2 piliers. Héros : cylindre 0,38 × 1,8 (player.tscn),
# contrôleur copié de player.gd (marche 7 m/s, accél. 60, air 0,4, saut 8, gravité ×2,2, dash 24 m/s × 9 ticks,
# recharge 42 ticks). Entrées pseudo-aléatoires à graine fixe, qui poussent contre les murs et les caisses.
#
# Mesures (à chaque tick t ≥ 10, dans la même image physique que le pas de référence) :
#  A. piste 1a  rejeu physique COMPLET : corps fantôme replacé à l'état de t−10, contrôleur + move_and_slide ×10
#  B. piste 1b  rejeu physique des VITESSES : fantôme replacé à la position de t−10, move_and_slide ×10 avec les
#               vitesses d'entrée enregistrées (aucun état de contrôleur à copier)
#  C. piste 2   mouvement pur : même contrôleur, collisions analytiques (sol plan, murs et caisses en boîtes)
#  D. correction réelle : l'état confirmé de t−10 est décalé de 0,3 m (recul reçu chez l'hôte) ; vérité = 1a depuis
#               l'état décalé ; on mesure 1b (vitesses) et le simple décalage (position + erreur, sans physique).

const DT := 1.0 / 60.0
const TICKS := 1800
const K := 10

var _ref: CharacterBody3D
var _ghost: CharacterBody3D
var _world: Node3D
var _boxes: Array = []   # [AABB] pour la piste 2
var _rng := RandomNumberGenerator.new()
var _frames: Array = []   # trame de chaque tick
var _states: Array = []   # état du contrôleur AVANT le pas du tick
var _pos_after: Array = []
var _vel_in: Array = []
var _tick := 0
var _pure := {}
var _stats := {"1a": [], "1b": [], "off": [], "1a_us": [], "1b_us": [], "pure": [], "pure_win": [],
	"d_1b": [], "d_off": []}


class Ctl:
	var vel := Vector3.ZERO
	var dash_left := 0
	var dash_cd := 0
	var dash_dir := Vector3.FORWARD
	var air_dash := false
	var jumped := false
	var on_floor := true

	func copy() -> Ctl:
		var c := Ctl.new()
		c.vel = vel
		c.dash_left = dash_left
		c.dash_cd = dash_cd
		c.dash_dir = dash_dir
		c.air_dash = air_dash
		c.jumped = jumped
		c.on_floor = on_floor
		return c


## Vitesse d'entrée du tick (avant move_and_slide), comme player.gd. `c` est modifié.
static func control(c: Ctl, f: Dictionary) -> Vector3:
	var g := 9.8 * 2.2
	c.dash_cd = maxi(c.dash_cd - 1, 0)
	var dir: Vector3 = f["dir"]
	if c.dash_left > 0:
		c.vel = c.dash_dir * 24.0
		c.dash_left -= 1
		if c.dash_left == 0:
			c.vel.x = c.dash_dir.x * 7.0
			c.vel.z = c.dash_dir.z * 7.0
		return c.vel
	if f["jump"] and (c.on_floor or not c.jumped):
		c.vel.y = 8.0
		c.jumped = true
	elif not c.on_floor:
		c.vel.y -= g * DT
	var accel := 60.0 if c.on_floor else 24.0
	var h := Vector3(c.vel.x, 0.0, c.vel.z).move_toward(dir * 7.0, accel * DT)
	c.vel.x = h.x
	c.vel.z = h.z
	if f["dash"] and c.dash_cd <= 0 and (c.on_floor or not c.air_dash) and dir.length() > 0.1:
		c.dash_dir = dir.normalized()
		c.dash_left = 9
		c.dash_cd = 42
		if not c.on_floor:
			c.air_dash = true
		c.vel = c.dash_dir * 24.0
	return c.vel


static func after_slide(c: Ctl, body: CharacterBody3D) -> void:
	c.vel = body.velocity
	c.on_floor = body.is_on_floor()
	if c.on_floor:
		c.jumped = false
		c.air_dash = false


func _body(layer: int) -> CharacterBody3D:
	var b := CharacterBody3D.new()
	var cs := CollisionShape3D.new()
	var shape := CylinderShape3D.new()
	shape.radius = 0.38
	shape.height = 1.8
	cs.shape = shape
	cs.position.y = 0.9
	b.add_child(cs)
	b.collision_layer = layer
	b.collision_mask = 1
	return b


func _static_box(center: Vector3, size: Vector3) -> void:
	var sb := StaticBody3D.new()
	var cs := CollisionShape3D.new()
	var shape := BoxShape3D.new()
	shape.size = size
	cs.shape = shape
	sb.add_child(cs)
	sb.position = center
	_world.add_child(sb)
	_boxes.append(AABB(center - size * 0.5, size))


func _initialize() -> void:
	_rng.seed = 18
	_world = Node3D.new()
	root.add_child(_world)
	_static_box(Vector3(0, -0.5, 0), Vector3(60, 1, 60))       # sol (dessus à y = 0)
	for s in [Vector3(0, 1.5, -12), Vector3(0, 1.5, 12)]:
		_static_box(s, Vector3(24, 3, 1))
	for s in [Vector3(-12, 1.5, 0), Vector3(12, 1.5, 0)]:
		_static_box(s, Vector3(1, 3, 24))
	for p in [Vector3(-5, 0.3, -4), Vector3(4, 0.3, -6), Vector3(6, 0.3, 3), Vector3(-3, 0.3, 5), Vector3(0, 0.3, 0.5),
			Vector3(-8, 0.3, -8)]:
		_static_box(p, Vector3(2.0, 0.6, 1.2))
	for p in [Vector3(-6, 1.5, 2), Vector3(3, 1.5, 7)]:
		_static_box(p, Vector3(1.2, 3, 1.2))
	_ref = _body(2)
	_ref.position = Vector3(0, 0.01, -9)
	_world.add_child(_ref)
	_ghost = _body(0)
	_world.add_child(_ghost)
	_ref.add_collision_exception_with(_ghost)
	_pure = {"c": Ctl.new(), "pos": _ref.position}
	_pure["c"].on_floor = true
	_states.append(Ctl.new())
	physics_frame.connect(_step)


func _frame_for(t: int) -> Dictionary:
	if t % 30 == 0 or _frames.is_empty():
		var a := _rng.randf() * TAU
		var d := Vector3(sin(a), 0, cos(a)) if _rng.randf() > 0.1 else Vector3.ZERO
		return {"dir": d, "jump": _rng.randf() < 0.25, "dash": _rng.randf() < 0.35}
	var last: Dictionary = _frames[_frames.size() - 1]
	return {"dir": last["dir"], "jump": _rng.randf() < 0.03, "dash": _rng.randf() < 0.02}


func _step() -> void:
	if _tick >= TICKS:
		_report()
		quit()
		return
	var f := _frame_for(_tick)
	_frames.append(f)
	# Référence : un pas par image physique (comme le jeu)
	var c: Ctl = (_states[_tick] as Ctl).copy()
	var v := control(c, f)
	_vel_in.append(v)
	_ref.velocity = v
	_ref.move_and_slide()
	after_slide(c, _ref)
	_states.append(c)
	_pos_after.append(_ref.global_position)
	_pure_step(f)
	_tick += 1
	if _tick > K:
		_measure()


## Piste 2 : même contrôleur, collisions analytiques (boîtes, cylindre approché par un carré de côté 0,76).
func _pure_step(f: Dictionary) -> void:
	var c: Ctl = _pure["c"]
	var v := control(c, f)
	var p: Vector3 = _pure["pos"] + v * DT
	var on_floor := false
	if p.y <= 0.0:
		p.y = 0.0
		on_floor = true
	for b: AABB in _boxes:
		var lo := b.position
		var hi := b.end
		if hi.y <= 0.0:
			continue
		if p.y >= hi.y - 0.05 and p.x + 0.38 > lo.x and p.x - 0.38 < hi.x and p.z + 0.38 > lo.z and p.z - 0.38 < hi.z \
				and (_pure["pos"] as Vector3).y >= hi.y - 0.05:
			p.y = maxf(p.y, hi.y)   # posé sur la caisse
			on_floor = on_floor or p.y == hi.y
			continue
		if p.y < hi.y and p.y + 1.8 > lo.y and p.x + 0.38 > lo.x and p.x - 0.38 < hi.x and p.z + 0.38 > lo.z and p.z - 0.38 < hi.z:
			var dx := minf(p.x + 0.38 - lo.x, hi.x - (p.x - 0.38))
			var dz := minf(p.z + 0.38 - lo.z, hi.z - (p.z - 0.38))
			if dx < dz:
				p.x = lo.x - 0.38 if p.x < b.get_center().x else hi.x + 0.38
				v.x = 0.0
			else:
				p.z = lo.z - 0.38 if p.z < b.get_center().z else hi.z + 0.38
				v.z = 0.0
	if on_floor and v.y < 0.0:
		v.y = 0.0
	c.vel = v
	c.on_floor = on_floor
	if on_floor:
		c.jumped = false
		c.air_dash = false
	_pure["pos"] = p
	_stats["pure"].append(p.distance_to(_ref.global_position))


func _place_ghost(pos: Vector3, floor_before: bool) -> void:
	_ghost.global_position = pos
	_ghost.velocity = Vector3.ZERO
	if floor_before:
		_ghost.apply_floor_snap()


func _measure() -> void:
	var t0 := _tick - K           # état confirmé : après le tick t0 − 1, avant le tick t0
	var confirmed: Vector3 = _pos_after[t0 - 1]
	var target: Vector3 = _pos_after[_tick - 1]
	var st0: Ctl = _states[t0]
	# 1a : rejeu complet
	var us := Time.get_ticks_usec()
	var c := st0.copy()
	_place_ghost(confirmed, st0.on_floor)
	for i in range(t0, _tick):
		_ghost.velocity = control(c, _frames[i])
		_ghost.move_and_slide()
		after_slide(c, _ghost)
	_stats["1a_us"].append(Time.get_ticks_usec() - us)
	_stats["1a"].append(_ghost.global_position.distance_to(target))
	# 1b : vitesses enregistrées
	us = Time.get_ticks_usec()
	_place_ghost(confirmed, st0.on_floor)
	for i in range(t0, _tick):
		_ghost.velocity = _vel_in[i]
		_ghost.move_and_slide()
	_stats["1b_us"].append(Time.get_ticks_usec() - us)
	_stats["1b"].append(_ghost.global_position.distance_to(target))
	# Piste 2 sur une fenêtre de 10 ticks depuis l'état confirmé
	_stats["pure_win"].append(_pure_window(t0, confirmed, st0).distance_to(target))
	# D : correction réelle (recul de 0,3 m vers +x chez l'hôte)
	var shifted := confirmed + Vector3(0.3, 0.0, 0.0)
	c = st0.copy()
	_place_ghost(shifted, st0.on_floor)
	for i in range(t0, _tick):
		_ghost.velocity = control(c, _frames[i])
		_ghost.move_and_slide()
		after_slide(c, _ghost)
	var truth := _ghost.global_position
	_place_ghost(shifted, st0.on_floor)
	for i in range(t0, _tick):
		_ghost.velocity = _vel_in[i]
		_ghost.move_and_slide()
	_stats["d_1b"].append(_ghost.global_position.distance_to(truth))
	_stats["d_off"].append((target + Vector3(0.3, 0.0, 0.0)).distance_to(truth))


func _pure_window(t0: int, from: Vector3, st0: Ctl) -> Vector3:
	var saved := _pure
	var saved_stats: Array = _stats["pure"]
	_stats["pure"] = []
	_pure = {"c": st0.copy(), "pos": from}
	for i in range(t0, _tick):
		_pure_step(_frames[i])
	var out: Vector3 = _pure["pos"]
	_pure = saved
	_stats["pure"] = saved_stats
	return out


static func _summary(a: Array) -> String:
	if a.is_empty():
		return "—"
	var s := a.duplicate()
	s.sort()
	var total := 0.0
	for x in s:
		total += float(x)
	var over5 := 0
	for x in s:
		if float(x) > 0.05:
			over5 += 1
	return "moy %.4f  p95 %.4f  max %.4f  >5cm %d/%d" % [total / s.size(), float(s[int(s.size() * 0.95)]), float(s[-1]), over5, s.size()]


static func _summary_us(a: Array) -> String:
	var s := a.duplicate()
	s.sort()
	var total := 0.0
	for x in s:
		total += float(x)
	return "moy %.0f µs  p95 %.0f µs  max %.0f µs" % [total / s.size(), float(s[int(s.size() * 0.95)]), float(s[-1])]


func _report() -> void:
	print("RESULT engine=%s ticks=%d k=%d" % [ProjectSettings.get_setting("physics/3d/physics_engine"), TICKS, K])
	print("RESULT 1a rejeu complet (m)        ", _summary(_stats["1a"]))
	print("RESULT 1a coût                     ", _summary_us(_stats["1a_us"]))
	print("RESULT 1b rejeu des vitesses (m)   ", _summary(_stats["1b"]))
	print("RESULT 1b coût                     ", _summary_us(_stats["1b_us"]))
	print("RESULT 2  mouvement pur, 10 ticks  ", _summary(_stats["pure_win"]))
	print("RESULT 2  mouvement pur, dérive    ", _summary(_stats["pure"]))
	print("RESULT D  correction 0,3 m : 1b    ", _summary(_stats["d_1b"]))
	print("RESULT D  correction 0,3 m : décalage seul ", _summary(_stats["d_off"]))
