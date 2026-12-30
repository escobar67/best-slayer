extends Node
## Chute physique d'un ennemi fait de pièces rigides, sans squelette (2026-12-30 : Soigneur et Volant). Avant, ils
## gonflaient puis disparaissaient en 0,2 s. Tué, l'ennemi rend ses pièces à la physique : les ailes du Volant battent
## encore pendant qu'il s'écrase, le Soigneur bascule et lâche son bâton, dont la lanterne s'éteint. Même élan, même
## bruit de chute, même plafond que les pantins à squelette (`enemy_ragdoll.gd`), même dissolution ensuite.
##
## Une pièce = les maillages qui portent (eux ou un parent, sous `Body`) la même étiquette `corpse_part`, posée par
## `enemy_shapes.gd` ; sans étiquette, un maillage va à la première pièce, le tronc. Réglages :
## `feedback.json > enemy_ragdoll > types > <id> > parts` : `part` (étiquette), `mass` (kg), `swing` / `twist`
## (degrés), `anchor` (m, repère du corps ; absent = origine du nœud étiqueté), `free` (pièce lâchée, sans lien).
##
## Au-delà du plafond, en effets bas ou sans écran : la dépouille tombe d'un bloc, sans physique. Présentation seule
## (ADR-0005) : aucune collision de jeu, rien dans la simulation ne la lit.
##   var corpse := PartsCorpse.new(); enemy.add_child(corpse); corpse.setup(enemy)

const GameData := preload("res://src/core/game_data.gd")
const EnemyRagdoll := preload("res://src/gameplay/enemies/enemy_ragdoll.gd")
const BossRagdoll := preload("res://src/gameplay/bosses/boss_ragdoll.gd")
const EnemyDissolve := preload("res://src/vfx/enemy_dissolve.gd")
const CrowdVariety := preload("res://src/vfx/crowd_variety.gd")
const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const TAG := &"corpse_part"

var enemy: Node3D
var _id := ""


## Se branche sur la mort de `p_enemy` ; sans réglage `parts` pour son type, ne fait rien.
func setup(p_enemy: Node3D) -> void:
	enemy = p_enemy
	_id = str(enemy.get("enemy_id"))
	name = "PartsCorpse"
	if not (_type_cfg().get("parts", []) as Array).is_empty():
		enemy.connect("died", _on_died)


func _type_cfg() -> Dictionary:
	return ((_cfg().get("types", {}) as Dictionary).get(_id, {})) as Dictionary


static func _cfg() -> Dictionary:
	return GameData.get_domain("feedback").get("enemy_ragdoll", {})


func _on_died(_enemy: Node3D) -> void:
	_fall.call_deferred()


## Maillages visibles de `body` rangés par pièce : { étiquette: [MeshInstance3D…] }. Pure (ne déplace rien).
static func split(body: Node3D) -> Dictionary:
	var out := {}
	for mi: MeshInstance3D in body.find_children("*", "MeshInstance3D", true, false):
		if not mi.is_visible_in_tree() or mi.mesh == null:
			continue
		var tag := ""
		var n: Node = mi
		while n != null and n != body:
			if n.has_meta(TAG):
				tag = str(n.get_meta(TAG))
				break
			n = n.get_parent()
		if not out.has(tag):
			out[tag] = []
		(out[tag] as Array).append(mi)
	return out


func _fall() -> void:
	if not is_instance_valid(enemy) or not enemy.is_inside_tree():
		return
	var body := enemy.get_node_or_null("Body") as Node3D
	var world := enemy.get_parent()
	if body == null or world == null:
		return
	var holder := world.get_node_or_null("Depouilles")
	if holder == null:
		holder = Node3D.new()
		holder.name = "Depouilles"
		world.add_child(holder)
		world.move_child(holder, 0)   # premier enfant : jamais pris pour « le dernier ennemi apparu »
	var corpse := Node3D.new()
	corpse.name = "Depouille"
	holder.add_child(corpse)
	corpse.global_position = enemy.global_position
	var cfg := _cfg()
	var type := _type_cfg()
	var vid := enemy.get_instance_id()
	var origin: Vector3 = enemy.get("last_hit_origin")
	var killer: Variant = enemy.get("killer")
	if origin == Vector3.ZERO and killer is Node3D and is_instance_valid(killer):
		origin = (killer as Node3D).global_position
	var away := enemy.global_position - origin if origin != Vector3.ZERO else enemy.global_basis.z
	var velocity: Variant = enemy.get("velocity")
	var go := EnemyRagdoll.impulse(cfg, _id, away, bool(enemy.get("last_hit_heavy")),
		velocity if velocity is Vector3 else Vector3.ZERO, CrowdVariety.signed(vid, 131))
	var tint_src: Variant = enemy.get("_base_color")
	var tall := float(type.get("height_m", 1.6)) * body.global_basis.get_scale().y
	var pieces := split(body)
	var bodies: Array[RigidBody3D] = []
	var pivot: Node3D
	if EnemyRagdoll.has_room(corpse, cfg):
		bodies = _loosen(corpse, body, pieces, type, go)
	else:
		pivot = _topple(corpse, pieces, away, type)
	_dim(corpse)
	var fade := EnemyDissolve.config(GameData.get_domain("feedback"))
	var plan := EnemyDissolve.timeline(fade, float(cfg.get("fall_s", 4.6)) if pivot == null else 1.6)
	var tint := EnemyDissolve.edge_tint(tint_src if tint_src is Color else Color.WHITE, fade)
	var tween := corpse.create_tween()
	tween.tween_interval(float(plan["start"]))
	tween.tween_callback(_dissolve.bind(corpse, bodies, pivot, fade, tint, EnemyDissolve.seed_for(vid), tall, float(plan["duration"])))


## Pièces rendues à la physique. Renvoie les corps, tronc en premier.
static func _loosen(corpse: Node3D, body: Node3D, pieces: Dictionary, type: Dictionary, go: Dictionary) -> Array[RigidBody3D]:
	var sim := Node3D.new()
	sim.name = "Pantin"
	corpse.add_child(sim)
	sim.add_to_group(EnemyRagdoll.GROUP)
	var frame := body.global_basis.orthonormalized()
	var bodies: Array[RigidBody3D] = []
	var feet := INF
	var top := -INF
	for part: Dictionary in type["parts"]:
		var meshes: Array = pieces.get(str(part.get("part", "")), [])
		if meshes.is_empty():
			continue
		var anchor: Vector3 = _anchor(body, meshes, part)
		var points := _hull(meshes)
		var center := Vector3.ZERO
		for p in points:
			center += p / points.size()
			feet = minf(feet, p.y)
			top = maxf(top, p.y)
		var rb := RigidBody3D.new()
		rb.name = "PB_" + (str(part["part"]) if str(part.get("part", "")) != "" else "tronc")
		rb.mass = float(part.get("mass", 2.0))
		rb.linear_damp = float(part.get("linear_damp", 0.1))
		rb.angular_damp = float(part.get("angular_damp", 1.5))
		rb.collision_layer = BossRagdoll.CROWD_LAYER
		rb.collision_mask = BossRagdoll.WORLD_LAYER | BossRagdoll.CROWD_LAYER
		rb.physics_material_override = PhysicsMaterial.new()
		rb.physics_material_override.friction = float(type.get("friction", 0.8))
		rb.physics_material_override.bounce = float(type.get("bounce", 0.1))
		sim.add_child(rb)
		rb.global_transform = Transform3D(frame, center)
		var shape := ConvexPolygonShape3D.new()
		var local := PackedVector3Array()
		for p in points:
			local.append(rb.to_local(p))
		shape.points = local
		var col := CollisionShape3D.new()
		col.shape = shape
		rb.add_child(col)
		for mi: MeshInstance3D in meshes:
			mi.reparent(rb)
		for other in bodies:
			rb.add_collision_exception_with(other)
		if not bodies.is_empty() and not bool(part.get("free", false)):
			_tie(sim, bodies[0], rb, anchor, center, part)
		bodies.append(rb)
	for rb in bodies:
		var share := clampf((rb.global_position.y - feet) / maxf(top - feet, 0.01), 0.0, 1.0)
		rb.linear_velocity = (go["push"] as Vector3) + (go["topple"] as Vector3) * share
		rb.angular_velocity = go["spin"]
	var landing: Dictionary = (_cfg().get("landing", {}) as Dictionary).duplicate()
	if not landing.is_empty():
		landing["sound"] = type.get("sound", landing.get("sound", ""))
		var watch := EnemyRagdoll.Landing.new()
		watch.cfg = landing
		sim.add_child(watch)
	return bodies


static func _anchor(body: Node3D, meshes: Array, part: Dictionary) -> Vector3:
	var a: Array = part.get("anchor", [])
	if a.size() == 3:
		return body.to_global(Vector3(float(a[0]), float(a[1]), float(a[2])))
	var n: Node = meshes[0]
	while n != body and not n.has_meta(TAG):
		n = n.get_parent()
	return (n as Node3D).global_position


## Enveloppe d'une pièce : les coins des boîtes de ses maillages (monde), assez justes pour se poser à plat.
static func _hull(meshes: Array) -> PackedVector3Array:
	var out := PackedVector3Array()
	for mi: MeshInstance3D in meshes:
		var box := mi.mesh.get_aabb().grow(0.01)
		for i in 8:
			out.append(mi.global_transform * box.get_endpoint(i))
	return out


## Rotule entre le tronc et une pièce : l'axe de torsion (X du joint) va de l'attache au centre de la pièce.
static func _tie(sim: Node3D, trunk: RigidBody3D, limb: RigidBody3D, anchor: Vector3, center: Vector3, part: Dictionary) -> void:
	var x := (center - anchor).normalized() if center.distance_to(anchor) > 0.01 else Vector3.UP
	var y := x.cross(Vector3.FORWARD if absf(x.z) < 0.9 else Vector3.UP).normalized()
	var joint := ConeTwistJoint3D.new()
	joint.name = "Lien_" + String(limb.name)
	joint.swing_span = deg_to_rad(float(part.get("swing", 45.0)))
	joint.twist_span = deg_to_rad(float(part.get("twist", 25.0)))
	sim.add_child(joint)
	joint.global_transform = Transform3D(Basis(x, y, x.cross(y)), anchor)
	joint.node_a = joint.get_path_to(trunk)
	joint.node_b = joint.get_path_to(limb)


## Sans physique : la dépouille bascule d'un bloc dans le sens du coup et rejoint le sol, avec un léger rebond.
static func _topple(corpse: Node3D, pieces: Dictionary, away: Vector3, type: Dictionary) -> Node3D:
	var pivot := Node3D.new()
	pivot.name = "Bloc"
	corpse.add_child(pivot)
	for tag: String in pieces:
		for mi: MeshInstance3D in pieces[tag]:
			mi.reparent(pivot)
	var at := corpse.global_position
	var hit := corpse.get_world_3d().direct_space_state.intersect_ray(PhysicsRayQueryParameters3D.create(
		at + Vector3.UP * 0.5, at + Vector3.DOWN * 8.0, BossRagdoll.WORLD_LAYER))
	var drop := maxf(at.y - (hit["position"] as Vector3).y, 0.0) if not hit.is_empty() else 0.0
	var flat := Vector3(away.x, 0.0, away.z).normalized() if Vector2(away.x, away.z).length() > 0.01 else Vector3.BACK
	var axis := Vector3.UP.cross(flat)
	var angle := deg_to_rad(float(type.get("topple_deg", 84.0)))
	var lie := float(type.get("lie_m", 0.2))   # demi-épaisseur du corps couché : il se pose sur la dalle, pas dedans
	var time := maxf(sqrt(2.0 * drop / 9.8), 0.45)
	var turn := func(k: float) -> void:
		pivot.basis = Basis(axis, angle * k)
		pivot.position = flat * 0.4 * k + Vector3.UP * (lie * k)
	var tween := corpse.create_tween().set_parallel(true)
	tween.tween_property(corpse, "position:y", corpse.position.y - drop, time).set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_IN)
	tween.tween_method(turn, 0.0, 1.0, time * 1.5).set_trans(Tween.TRANS_BOUNCE).set_ease(Tween.EASE_OUT)
	return pivot


## Lanterne, yeux et veines s'éteignent en vacillant : la vie quitte la dépouille.
static func _dim(corpse: Node3D) -> void:
	var tween := corpse.create_tween().set_parallel(true)
	var done := {}
	for mi: MeshInstance3D in corpse.find_children("*", "MeshInstance3D", true, false):
		var m := mi.material_override as BaseMaterial3D
		if m != null and m.emission_enabled and not done.has(m):
			done[m] = true
			tween.tween_property(m, "emission_energy_multiplier", 0.0, 0.7).set_trans(Tween.TRANS_ELASTIC).set_ease(Tween.EASE_IN)
			# Le verre clair renvoie la lumière du jour : sans ceci, une lanterne éteinte paraît encore allumée
			if m.emission_texture == null and m.emission.get_luminance() * m.emission_energy_multiplier > 0.15:
				tween.tween_property(m, "albedo_color", m.albedo_color.darkened(0.85), 0.3).set_delay(0.5)
	for light: Light3D in corpse.find_children("*", "Light3D", true, false):
		tween.tween_property(light, "light_energy", 0.0, 0.7).set_trans(Tween.TRANS_ELASTIC).set_ease(Tween.EASE_IN)
	if done.is_empty():
		tween.kill()


## Dissolution commune aux ennemis ; chaque pièce libre brûle depuis son propre bout.
static func _dissolve(corpse: Node3D, bodies: Array[RigidBody3D], pivot: Node3D, cfg: Dictionary, tint: Color,
		pattern: float, tall: float, duration: float) -> void:
	for mi: MeshInstance3D in corpse.find_children("*", "MeshInstance3D", true, false):
		if mi.material_override != null and mi.mesh != null:   # la dissolution remplace les matières de surface
			var src := mi.material_override as BaseMaterial3D
			if src != null and src.vertex_color_use_as_albedo:
				src = src.duplicate() as BaseMaterial3D
				src.albedo_color = Color(0.115, 0.068, 0.063)   # teinte moyenne du cuir (enemy_shapes.gd > _membrane_mesh)
			for i in mi.mesh.get_surface_count():
				mi.set_surface_override_material(i, src)
			mi.material_override = null
	var groups: Array = []   # [nœud suivi, matières]
	if pivot != null:
		groups.append([pivot, EnemyDissolve.apply(pivot, cfg, tint, pattern)])
	for rb in bodies:
		groups.append([rb, EnemyDissolve.apply(rb, cfg, tint, pattern)])
	var trunk: Node3D = pivot if pivot != null else (bodies[0] if not bodies.is_empty() else null)
	var step := func(v: float) -> void:
		for g: Array in groups:
			var n := g[0] as Node3D
			if not is_instance_valid(n):
				continue
			EnemyDissolve.set_progress(g[1], v)
			var up := n.global_basis.y.normalized() * tall
			EnemyDissolve.set_axis(g[1], up)
			EnemyDissolve.set_origin(g[1], n.global_position if n == pivot else n.global_position - up * 0.5)
	step.call(0.0)
	if trunk != null:
		var at := trunk.global_position
		FxBursts.emit(corpse.get_parent(), FxBursts.EMBERS, at, Vector3.UP, tint, int(cfg.get("embers", 10)), 1.0,
			float(cfg.get("ember_size", 0.9)), duration)
	var tween := corpse.create_tween()
	tween.tween_method(step, 0.0, 1.0, duration)
	tween.tween_callback(corpse.queue_free)
