extends GdUnitTestSuite
## Couvre : Volant (2026-12-17, GDD IA ennemie § Volant) dans une arène d'essai — il prend son altitude de vol ; cycle
## orbite → préparation → piqué → au sol → remontée ; dégâts seulement pendant le piqué (un coup par piqué) ; touchable
## en vol par les requêtes des kits (secteur de mêlée, zone, capsule à hauteur de buste) ; ×1,25 au sol ; une
## préparation interrompue l'abat au sol sans dégât ; il survole un obstacle bas ; les ennemis au sol ne butent pas
## contre lui ; déterminisme à graine égale ; aucun anneau ni disque au sol, la ligne reste en l'air.

const Rng := preload("res://src/core/rng.gd")
const EnemyTestArena := preload("res://tests/integration/enemies/fixtures/enemy_test_arena.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const Volant := preload("res://src/gameplay/enemies/volant.gd")
const P := preload("res://src/gameplay/enemies/enemy_phases.gd").Phase

var arena: Node3D


func before_test() -> void:
	Rng.authority_override = 1
	Rng.begin_match(17)
	arena = auto_free(EnemyTestArena.new())
	add_child(arena)
	await arena.ticks(2)


func after_test() -> void:
	Rng.authority_override = -1
	Rng.end_match()


func _wait_phase(e: Node3D, phase: int, max_ticks: int) -> bool:
	for i in max_ticks:
		if int(e.get("ai_phase")) == phase:
			return true
		await arena.ticks(1)
	return false


func _spawn_ready(at := Vector3(0, 0, -6.5)) -> Node3D:
	var v: Node3D = arena.spawn("volant", at)
	await arena.ticks(90)
	return v


func test_takes_off_to_its_fly_height() -> void:
	var v := await _spawn_ready()
	var h := float((v.get("data") as Dictionary)["fly_height"])
	assert_float(v.global_position.y).is_equal_approx(h, 0.15)
	assert_float(float(v.call("altitude"))).is_equal_approx(h, 0.15)


func test_full_cycle_orbit_prep_dive_ground_climb() -> void:
	var v := await _spawn_ready()
	var d: Dictionary = v.get("data")
	v.set("_cooldown", 0.0)
	assert_bool(await _wait_phase(v, P.WINDUP, 60)).is_true()
	await arena.ticks(20)
	assert_float(v.global_position.y).is_greater(float(d["fly_height"]))   # il se cabre en montant
	assert_bool(await _wait_phase(v, P.ACTIVE, 90)).is_true()
	assert_bool(await _wait_phase(v, P.RECOVER, 90)).is_true()
	await arena.ticks(20)
	assert_int(int(Volant.stage_of(int(v.get("ai_phase")), float(v.get("phase_time")), float(v.get("ground_time"))))) \
		.is_equal(Volant.Stage.GROUND)
	assert_float(float(v.call("altitude"))).is_less(0.25)                    # posé : fenêtre de punition
	assert_bool(await _wait_phase(v, P.MOVE, 200)).is_true()
	await arena.ticks(60)
	assert_float(float(v.call("altitude"))).is_equal_approx(float(d["fly_height"]), 0.2)


func test_damage_only_during_the_dive_once_per_dive() -> void:
	var v := await _spawn_ready()
	var hero: Node = arena.hero
	assert_int((hero.get("hits") as Array).size()).is_equal(0)   # orbite : rien
	v.set("_cooldown", 0.0)
	assert_bool(await _wait_phase(v, P.WINDUP, 60)).is_true()
	assert_bool(await _wait_phase(v, P.ACTIVE, 90)).is_true()
	assert_int((hero.get("hits") as Array).size()).is_equal(0)   # préparation : rien
	assert_bool(await _wait_phase(v, P.RECOVER, 90)).is_true()
	var hits: Array = hero.get("hits")
	assert_int(hits.size()).is_equal(1)
	assert_int(int(hits[0]["amount"])).is_equal(int(float((v.get("data") as Dictionary)["damage"])))
	await arena.ticks(60)
	assert_int((hero.get("hits") as Array).size()).is_equal(1)   # au sol : rien de plus


func test_hittable_in_flight_by_blade_height_queries() -> void:
	var v := await _spawn_ready(Vector3(0, 0, -3.0))
	v.set("move_speed", 0.0)
	v.set("_cooldown", 99.0)
	await arena.ticks(30)
	var world := (arena as Node3D).get_world_3d()
	var to := Vector3(v.global_position.x, 0.0, v.global_position.z)
	var reach := to.length() + 0.6
	# Secteur de mêlée d'un héros au sol (hauteur 2,6, décalage −0,4, comme hero_attack.gd)
	assert_array(HitQuery.wedge(world, Vector3.ZERO, to, reach, 40.0, HitQuery.LAYER_ENEMY, [arena.hero])).contains([v])
	# Zone au sol (disque de 2,4 m de haut)
	assert_array(HitQuery.disc(world, to, 1.0, HitQuery.LAYER_ENEMY)).contains([v])
	# Capsule de ruée à hauteur de buste (0,9 m, rayon 0,72 : la plus petite des kits)
	assert_array(HitQuery.sweep(world, Vector3(0, 0.9, 0), to + Vector3(0, 0.9, 0), 0.72, HitQuery.LAYER_ENEMY)).contains([v])


func test_grounded_takes_more_damage_than_flying() -> void:
	var v := await _spawn_ready()
	assert_float(float(v.call("incoming_multiplier", null))).is_equal(1.0)
	v.set("_cooldown", 0.0)
	assert_bool(await _wait_phase(v, P.RECOVER, 240)).is_true()
	assert_float(float(v.call("incoming_multiplier", null))).is_equal_approx(
			float((v.get("data") as Dictionary)["grounded_damage_mult"]), 0.0001)


func test_interrupted_prep_drops_him_to_the_ground_without_damage() -> void:
	var v := await _spawn_ready()
	v.set("_cooldown", 0.0)
	assert_bool(await _wait_phase(v, P.WINDUP, 60)).is_true()
	assert_bool(bool(v.call("interrupt_windup", null))).is_true()
	await arena.ticks(40)
	assert_int(int(v.get("ai_phase"))).is_equal(P.RECOVER)
	assert_float(float(v.call("altitude"))).is_less(0.25)
	assert_int((arena.hero.get("hits") as Array).size()).is_equal(0)


func test_flies_over_a_low_obstacle() -> void:
	arena.add_box(Vector3(0, 0.5, -10.0), Vector3(4, 1, 4))   # caisse de 1 m
	var v: Node3D = arena.spawn("volant", Vector3(0, 1.1, -10.0))
	v.set("_cooldown", 99.0)
	v.set("move_speed", 0.0)
	await arena.ticks(90)
	var h := float((v.get("data") as Dictionary)["fly_height"])
	assert_float(v.global_position.y).is_equal_approx(1.0 + h, 0.2)


func test_ground_enemies_do_not_bump_into_him() -> void:
	var v: Node3D = arena.spawn("volant", Vector3(4, 0, -8))
	var before: Node3D = arena.spawn("faucheur", Vector3(-4, 0, -8))
	await arena.ticks(2)
	var after: Node3D = arena.spawn("faucheur", Vector3(-6, 0, -8))
	await arena.ticks(2)
	for f: Node3D in [before, after]:
		assert_array((f as PhysicsBody3D).get_collision_exceptions()).contains([v])
	assert_int((v as CollisionObject3D).collision_mask).is_equal(1)


func _run_once(seed: int) -> Array:
	Rng.end_match()
	Rng.begin_match(seed)
	var v: Node3D = arena.spawn("volant", Vector3(0, 0, -7.0))
	await arena.ticks(150)
	var out := [v.global_position, float(v.get("_orbit_sign")), int(v.get("ai_phase"))]
	v.queue_free()
	await arena.ticks(2)
	return out


func test_same_seed_same_flight() -> void:
	var a := await _run_once(99)
	var b := await _run_once(99)
	assert_float((a[0] as Vector3).distance_to(b[0] as Vector3)).is_less(0.01)
	assert_float(float(a[1])).is_equal(float(b[1]))
	assert_int(int(a[2])).is_equal(int(b[2]))


func test_telegraph_is_in_the_air_never_a_ground_ring() -> void:
	var v := await _spawn_ready()
	v.set("_cooldown", 0.0)
	assert_bool(await _wait_phase(v, P.WINDUP, 60)).is_true()
	await arena.ticks(10)
	var line: MeshInstance3D = v.get("_line")
	assert_object(line).is_not_null()
	# La ligne finit au buste du héros : son point le plus bas reste au-dessus du sol
	var aabb := line.global_transform * line.get_aabb()
	assert_float(aabb.position.y).is_greater(0.4)
	var made: Array = v.find_children("*", "MeshInstance3D", true, false)
	for n in arena.get_children():
		if n is MeshInstance3D and (n as Node).is_in_group(&"fx"):
			made.append(n)
	var tori := 0
	var planes := 0
	for n in made:
		var m := (n as MeshInstance3D).mesh
		if m is TorusMesh:
			tori += 1
		if m is PlaneMesh and not (m is QuadMesh):
			planes += 1
	assert_int(tori).is_equal(0)
	assert_int(planes).is_equal(0)
	assert_bool(await _wait_phase(v, P.RECOVER, 120)).is_true()
	assert_object(v.get("_line")).is_null()
