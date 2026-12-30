extends GdUnitTestSuite
## Petits ennemis en pantin (2026-12-30, idée 6 des réels) : ils tombent dans le sens du coup, se posent sur le sol,
## disparaissent, et ne pèsent rien sur la partie (plafond, repli sur la mort animée, aucune collision de jeu).

const EnemyRagdoll := preload("res://src/gameplay/enemies/enemy_ragdoll.gd")
const BossRagdoll := preload("res://src/gameplay/bosses/boss_ragdoll.gd")
const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const SCENES := {"faucheur": "enemy", "tank": "tank", "tireur": "enemy_ranged", "petard": "petard", "fissureur": "fissureur"}
## Ennemis en pièces rigides, sans squelette (parts_corpse.gd).
const PARTS := {"soigneur": 5, "volant": 4}

var _world: Node3D


func before_test() -> void:
	Rng.authority_override = 1
	Rng.begin_match(17)
	EnemyRagdoll.allow_headless = true
	_world = auto_free(Node3D.new())
	add_child(_world)
	var body := StaticBody3D.new()
	var shape := CollisionShape3D.new()
	shape.shape = WorldBoundaryShape3D.new()
	body.add_child(shape)
	_world.add_child(body)


func after_test() -> void:
	EnemyRagdoll.allow_headless = false
	Rng.authority_override = -1
	Rng.end_match()
	await get_tree().process_frame


func _spawn(id: String, at: Vector3) -> CharacterBody3D:
	var e := (load("res://src/gameplay/enemies/%s.tscn" % SCENES.get(id, id)) as PackedScene).instantiate() as CharacterBody3D
	_world.add_child(e)
	e.global_position = at + Vector3.UP * 1.0
	return e


func _pantins() -> Array[Node]:
	return get_tree().get_nodes_in_group(EnemyRagdoll.GROUP)


func _physics(n: int) -> void:
	for i in n:
		await get_tree().physics_frame


## Chaque type tombe : le bassin descend, le corps part dans le sens du coup et rien ne traverse le sol.
func test_every_type_falls_away_from_the_blow_and_lands() -> void:
	var x := 0.0
	var made := {}
	for id: String in SCENES:
		var e := _spawn(id, Vector3(x, 0, 0))
		made[id] = [e, x]
		x += 6.0
	await _physics(40)
	for id: String in made:
		var e: CharacterBody3D = made[id][0]
		var from: Vector3 = e.global_position + Vector3(0, 0, 2.0)   # frappé depuis +Z : il doit partir vers −Z
		made[id].append(e.global_position)
		Combat.hit(e, 100000.0, from, 4.0, {})
	await _physics(4)
	assert_int(_pantins().size()).is_equal(SCENES.size())
	await _physics(75)
	var seen := _pantins()
	assert_int(seen.size()).is_equal(SCENES.size())
	for sim: PhysicalBoneSimulator3D in seen:
		var root := sim.get_child(0) as PhysicalBone3D
		var id := ""
		for k: String in made:
			if absf(root.global_position.x - float(made[k][1])) < 3.0:
				id = k
		var probe := BossRagdoll.probe(sim)
		var start: Vector3 = made[id][2]
		assert_float(root.global_position.z).override_failure_message("%s part à l'opposé du coup" % id).is_less(start.z - 0.15)
		assert_float(float(probe["low"])).override_failure_message("%s traverse le sol" % id).is_greater(-0.12)
		assert_float(float(probe["low"])).override_failure_message("%s flotte" % id).is_less(0.35)
		if id in ["tireur", "petard"]:
			continue   # boules : elles roulent, leur centre ne descend pas
		var chest := (sim.get_child(1) as Node3D).global_position.y - start.y
		assert_float(chest).override_failure_message("%s reste debout : buste à %.2f m" % [id, chest]).is_less(0.7)


## Aucun membre ne se détache : chaque os garde sa distance à l'os qui le porte, du choc à la fin de la chute (les jambes
## du Pétard partaient seules, 2026-12-30).
func test_no_limb_comes_off_while_falling() -> void:
	var x := 0.0
	for id: String in SCENES:
		_spawn(id, Vector3(x, 0, 0))
		x += 6.0
	await _physics(40)
	for e in _world.get_children():
		if e is CharacterBody3D:
			Combat.hit(e, 100000.0, (e as Node3D).global_position + Vector3(0, 0, 2.0), 4.0, {})
	await _physics(4)
	assert_int(_pantins().size()).is_equal(SCENES.size())
	for step in 10:
		await _physics(8)
		for sim: PhysicalBoneSimulator3D in _pantins():
			var skel := sim.get_parent() as Skeleton3D
			var bodies := sim.find_children("*", "PhysicalBone3D", false, false)
			var held := bodies.map(func(b: PhysicalBone3D) -> int: return skel.find_bone(b.bone_name))
			for b: PhysicalBone3D in bodies.slice(1):
				var bone := skel.find_bone(b.bone_name)
				var parent := skel.get_bone_parent(bone)
				var holder := parent
				while holder >= 0 and holder not in held:
					holder = skel.get_bone_parent(holder)
				assert_int(holder).override_failure_message("%s : %s n'est relié à rien" % [skel.owner, b.bone_name]).is_greater_equal(0)
				var rest := skel.get_bone_rest(bone).origin.length()
				var now := (skel.get_bone_global_pose(bone).origin - skel.get_bone_global_pose(parent).origin).length()
				var gap := absf(now - rest) * skel.global_basis.get_scale().x
				assert_float(gap).override_failure_message("%s : %s s'écarte de %.2f m" % [skel.owner, b.bone_name, gap]).is_less(0.12)


func test_heavy_blow_throws_further_than_a_light_one() -> void:
	var cfg: Dictionary = GameData.get_domain("feedback")["enemy_ragdoll"]
	var light := EnemyRagdoll.impulse(cfg, "faucheur", Vector3.FORWARD, false, Vector3.ZERO, 0.0)
	var heavy := EnemyRagdoll.impulse(cfg, "faucheur", Vector3.FORWARD, true, Vector3.ZERO, 0.0)
	assert_float((heavy["push"] as Vector3).length()).is_greater((light["push"] as Vector3).length() * 1.5)
	var tank := EnemyRagdoll.impulse(cfg, "tank", Vector3.FORWARD, true, Vector3.ZERO, 0.0)
	assert_float((tank["push"] as Vector3).length()).is_less((heavy["push"] as Vector3).length())


func test_crowd_is_capped_and_the_rest_keeps_the_animated_death() -> void:
	var cfg: Dictionary = GameData.get_domain("feedback")["enemy_ragdoll"]
	assert_int(EnemyRagdoll.limit(cfg, 0)).is_equal(0)
	var most := EnemyRagdoll.limit(cfg, 2)
	var crowd: Array[CharacterBody3D] = []
	for i in most + 4:
		crowd.append(_spawn("faucheur", Vector3((i % 5) * 2.5, 0, (i / 5) * 2.5)))
	await _physics(20)
	for e in crowd:
		Combat.hit(e, 100000.0, e.global_position + Vector3.BACK, 4.0, {})
	await _physics(4)
	assert_int(_pantins().size()).is_between(1, most)
	assert_int(_world.get_node("Depouilles").get_child_count()).is_equal(most + 4)


## Aucune incidence sur la partie : couche à part, seul le décor arrête le corps, et tout est libéré.
func test_ragdoll_is_presentation_only_and_cleans_up() -> void:
	var e := _spawn("faucheur", Vector3.ZERO)
	await _physics(20)
	Combat.hit(e, 100000.0, e.global_position + Vector3.BACK, 4.0, {})
	await _physics(4)
	var sim := _pantins()[0]
	for b: Node in sim.find_children("*", "PhysicalBone3D", false, false):
		assert_int((b as PhysicalBone3D).collision_layer).is_equal(BossRagdoll.CROWD_LAYER)
		assert_int((b as PhysicalBone3D).collision_mask).is_equal(BossRagdoll.WORLD_LAYER | BossRagdoll.CROWD_LAYER)
	await _physics(170)
	assert_array(_pantins()).is_empty()
	assert_object(_world.get_node_or_null("Depouilles/Depouille")).is_null()


func test_body_is_heard_once_when_it_lands() -> void:
	var e := _spawn("tank", Vector3.ZERO)
	await _physics(20)
	var events: Dictionary = Audio.cfg["events"]
	for id: String in ["pantin_chute_leger", "pantin_chute_lourd"]:
		assert_bool(events.has(id)).is_true()
	EnemyRagdoll.Landing.last_sound = -10.0
	Combat.hit(e, 100000.0, e.global_position + Vector3.BACK, 4.0, {"empowered": true})
	await _physics(4)
	var sim := _pantins()[0]
	assert_int(sim.find_children("*", "Node", false, false).filter(func(n: Node) -> bool: return not n is Node3D).size()).is_equal(1)
	await _physics(70)
	assert_float(EnemyRagdoll.Landing.last_sound).is_greater(0.0)
	assert_int(sim.find_children("*", "Node", false, false).filter(func(n: Node) -> bool: return not n is Node3D).size()).is_equal(0)


## Deux dépouilles ne se traversent plus : jetée sur une autre, la seconde s'arrête contre elle ou s'empile (2026-12-30).
func test_two_corpses_do_not_pass_through_each_other() -> void:
	var a := _spawn("petard", Vector3.ZERO)
	var b := _spawn("petard", Vector3(0, 0, 1.6))
	await _physics(30)
	Combat.hit(a, 100000.0, a.global_position + Vector3.BACK * 0.01, 0.0, {})
	Combat.hit(b, 100000.0, b.global_position + Vector3.BACK * 2.0, 4.0, {"empowered": true})
	await _physics(4)
	assert_int(_pantins().size()).is_equal(2)
	var first := _pantins()[0].get_child(0) as Node3D
	var second := _pantins()[1].get_child(0) as Node3D
	var room := float(first.get_meta(&"radius_m")) + float(second.get_meta(&"radius_m"))
	var nearest := INF
	for i in 90:
		await _physics(1)
		nearest = minf(nearest, first.global_position.distance_to(second.global_position))
	assert_float(nearest).override_failure_message("les corps se traversent : centres à %.2f m pour %.2f m de rayons" % [nearest, room]) \
		.is_greater(room * 0.75)
	assert_float(nearest).override_failure_message("les corps ne se sont jamais rencontrés (%.2f m)" % nearest).is_less(room * 1.5)


## Soigneur et Volant : la mort rend leurs pièces à la physique, tout touche le sol, les ailes tiennent au corps, et rien
## ne reste après la dissolution.
func test_enemies_without_skeleton_fall_in_pieces() -> void:
	var x := 0.0
	for id: String in PARTS:
		_spawn(id, Vector3(x, 0, 0))
		x += 8.0
	await _physics(40)
	for e in _world.get_children():
		if e is CharacterBody3D:
			Combat.hit(e, 100000.0, (e as Node3D).global_position + Vector3(0, 0, 2.0), 4.0, {})
	await _physics(3)
	assert_int(_pantins().size()).is_equal(PARTS.size())
	var start := {}
	var ties := {}
	for sim: Node in _pantins():
		var bodies := sim.find_children("*", "RigidBody3D", false, false)
		assert_int(bodies.size()).is_equal(PARTS["soigneur"] if bodies.size() == 5 else PARTS["volant"])
		for b: RigidBody3D in bodies:
			start[b] = b.global_position
			assert_int(b.collision_mask & ~(BossRagdoll.WORLD_LAYER | BossRagdoll.CROWD_LAYER)).is_equal(0)
			if b != bodies[0] and b.name != "PB_baton":
				ties[b] = [bodies[0], b.global_position.distance_to((bodies[0] as Node3D).global_position)]
	for step in 14:
		await _physics(8)
		for b: RigidBody3D in ties:
			var far := b.global_position.distance_to((ties[b][0] as Node3D).global_position)
			assert_float(far).override_failure_message("%s se détache : %.2f m" % [b.name, far]).is_less(float(ties[b][1]) * 1.6 + 0.2)
	for b: RigidBody3D in start:
		assert_float(b.global_position.y).override_failure_message("%s ne tombe pas : %.2f m, parti de %.2f" % [b.name, b.global_position.y, (start[b] as Vector3).y]).is_between(-0.1, 1.3)
	for sim: Node in _pantins():
		var trunk := sim.get_child(0) as RigidBody3D
		assert_float(trunk.global_position.z).is_less((start[trunk] as Vector3).z - 0.15)
	await _physics(150)
	assert_array(_pantins()).is_empty()
	assert_object(_world.get_node_or_null("Depouilles/Depouille")).is_null()


## Effets bas ou plafond atteint : la dépouille tombe d'un bloc, rejoint le sol et se dissout.
func test_enemies_without_skeleton_still_leave_a_body_without_physics() -> void:
	EnemyRagdoll.allow_headless = false
	var e := _spawn("volant", Vector3.ZERO)
	await _physics(60)
	var high := e.global_position.y
	assert_float(high).is_greater(0.8)
	Combat.hit(e, 100000.0, e.global_position + Vector3.BACK, 4.0, {})
	await _physics(50)
	assert_array(_pantins()).is_empty()
	var corpse := _world.get_node("Depouilles/Depouille") as Node3D
	assert_float(corpse.global_position.y).is_less(0.1)
	await _physics(130)
	assert_object(_world.get_node_or_null("Depouilles/Depouille")).is_null()


## Chute d'un bloc : on l'entend toucher le sol, une Élite se couche SUR la dalle, et rien ne flotte au-dessus du vide.
func test_body_without_physics_lands_loudly_and_never_floats() -> void:
	EnemyRagdoll.allow_headless = false
	var elite := _spawn("soigneur", Vector3.ZERO)
	var lost := _spawn("volant", Vector3(6, 0, 0))
	await _physics(30)
	(elite.get_node("Body") as Node3D).scale = Vector3.ONE * 1.6
	lost.global_position = Vector3(400, 100, 0)   # au-dessus du vide : aucun sol à portée
	EnemyRagdoll.Landing.last_sound = -10.0
	for e: Node3D in [elite, lost]:
		Combat.hit(e, 100000.0, e.global_position + Vector3.BACK, 4.0, {})
	await _physics(45)
	assert_float(EnemyRagdoll.Landing.last_sound).is_greater(0.0)
	var lie := float(GameData.get_domain("feedback")["enemy_ragdoll"]["types"]["soigneur"]["lie_m"])
	var found := 0
	for corpse: Node3D in _world.get_node("Depouilles").get_children():
		if corpse.global_position.x > 200.0:
			found += 1
			assert_float(corpse.global_position.y).is_less(99.0)
		elif corpse.has_node("Bloc"):
			found += 1
			assert_float((corpse.get_node("Bloc") as Node3D).position.y).is_equal_approx(lie * 1.6, 0.02)
	assert_int(found).is_equal(2)


## La robe du mort garde sa couleur, même tué pendant sa préparation (corps lumineux) ; seule la lanterne s'éteint.
func test_only_the_lantern_goes_dark() -> void:
	var e := _spawn("soigneur", Vector3.ZERO)
	await _physics(30)
	var before := {}   # couleurs du vivant, avant l'éclair blanc du coup
	for mi: MeshInstance3D in e.get_node("Body").find_children("*", "MeshInstance3D", true, false):
		if mi.material_override is BaseMaterial3D:
			before[mi] = (mi.material_override as BaseMaterial3D).albedo_color
	e.call("set_glow", 1.5)
	Combat.hit(e, 100000.0, e.global_position + Vector3.BACK, 4.0, {})
	await _physics(68)
	var dark := 0
	for mi: MeshInstance3D in before:
		if not mi.is_inside_tree():
			continue
		var m := mi.material_override as BaseMaterial3D
		if m.has_meta(&"corpse_light"):
			dark += 1
			assert_float(m.albedo_color.v).is_less((before[mi] as Color).v * 0.4)
		else:
			assert_float(m.albedo_color.v).override_failure_message("%s : %s devient %s" % [mi.name, before[mi], m.albedo_color]).is_equal_approx((before[mi] as Color).v, 0.03)
	assert_int(dark).is_equal(1)


## Le Volant mort se couche : il restait assis sur ses pattes, le bec à plus de 40° en l'air, une fois sur deux.
func test_a_dead_volant_ends_up_lying_down() -> void:
	for i in 6:
		_spawn("volant", Vector3(i * 9.0, 0, 0))
	await _physics(40)
	for e in _world.get_children():
		if e is CharacterBody3D:
			Combat.hit(e, 100000.0, (e as Node3D).global_position + Vector3(0, 0, -2.0), 4.0, {})
	await _physics(100)
	assert_int(_pantins().size()).is_equal(6)
	for sim: Node in _pantins():
		var nose := -(sim.get_child(0) as Node3D).global_basis.z
		assert_float(rad_to_deg(asin(clampf(nose.y, -1.0, 1.0)))).override_failure_message("le Volant reste assis, bec en l'air").is_less(30.0)
