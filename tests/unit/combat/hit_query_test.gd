extends GdUnitTestSuite
## Couvre : ADR-0004 — requêtes de forme (secteur, disque, capsule balayée) et registre « déjà touché ».

const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const HitRegistry := preload("res://src/gameplay/combat/hit_registry.gd")


func _dummy(pos: Vector3, layer: int) -> CharacterBody3D:
	var body := CharacterBody3D.new()
	body.collision_layer = layer
	var shape := CollisionShape3D.new()
	var cap := CapsuleShape3D.new()
	cap.radius = 0.4
	cap.height = 1.8
	shape.shape = cap
	shape.position.y = 0.9
	body.add_child(shape)
	add_child(auto_free(body))
	body.global_position = pos
	return body


func _settle() -> void:
	await get_tree().physics_frame
	await get_tree().physics_frame


func test_wedge_hits_in_front_only() -> void:
	var front := _dummy(Vector3(0, 0, -2), HitQuery.LAYER_ENEMY)
	var behind := _dummy(Vector3(0, 0, 2), HitQuery.LAYER_ENEMY)
	var side := _dummy(Vector3(2, 0, 0), HitQuery.LAYER_ENEMY)
	await _settle()
	var hits := HitQuery.wedge(get_viewport().world_3d, Vector3.ZERO, Vector3.FORWARD, 2.8, 70.0, HitQuery.LAYER_ENEMY)
	assert_bool(hits.has(front)).is_true()
	assert_bool(hits.has(behind)).is_false()
	assert_bool(hits.has(side)).is_false()


func test_wedge_range_limit() -> void:
	var far := _dummy(Vector3(0, 0, -5), HitQuery.LAYER_ENEMY)
	await _settle()
	assert_bool(HitQuery.wedge(get_viewport().world_3d, Vector3.ZERO, Vector3.FORWARD, 2.8, 70.0, HitQuery.LAYER_ENEMY).has(far)).is_false()


func test_wedge_follows_direction() -> void:
	var east := _dummy(Vector3(2, 0, 0), HitQuery.LAYER_ENEMY)
	await _settle()
	assert_bool(HitQuery.wedge(get_viewport().world_3d, Vector3.ZERO, Vector3.RIGHT, 2.8, 70.0, HitQuery.LAYER_ENEMY).has(east)).is_true()


func test_layers_are_respected() -> void:
	var hero := _dummy(Vector3(0, 0, -1), HitQuery.LAYER_HERO)
	await _settle()
	assert_bool(HitQuery.disc(get_viewport().world_3d, Vector3.ZERO, 3.0, HitQuery.LAYER_ENEMY).has(hero)).is_false()
	assert_bool(HitQuery.disc(get_viewport().world_3d, Vector3.ZERO, 3.0, HitQuery.LAYER_HERO).has(hero)).is_true()


func test_exclude_self() -> void:
	var me := _dummy(Vector3.ZERO, HitQuery.LAYER_ENEMY)
	await _settle()
	assert_bool(HitQuery.disc(get_viewport().world_3d, Vector3.ZERO, 3.0, HitQuery.LAYER_ENEMY, [me]).has(me)).is_false()


func test_sweep_hits_target_crossed_between_two_ticks() -> void:
	# Un bond à 14 m/s traverse une cible entre deux ticks : la capsule balayée la touche (ADR-0004 critère de validation)
	var target := _dummy(Vector3(0, 0, -3), HitQuery.LAYER_HERO)
	await _settle()
	var world := get_viewport().world_3d
	var from := Vector3(0, 0.9, -1)
	var to := Vector3(0, 0.9, -5)
	assert_bool(HitQuery.sweep(world, from, to, 0.3, HitQuery.LAYER_HERO).has(target)).is_true()
	# Un simple test de point à l'arrivée l'aurait manquée
	assert_bool(HitQuery.sphere(world, to, 0.3, HitQuery.LAYER_HERO).has(target)).is_false()


func test_box_laser() -> void:
	var inside := _dummy(Vector3(0, 0, -6), HitQuery.LAYER_HERO)
	var outside := _dummy(Vector3(3, 0, -6), HitQuery.LAYER_HERO)
	await _settle()
	var hits := HitQuery.box(get_viewport().world_3d, Vector3.ZERO, Vector3.FORWARD, 15.0, 0.9, HitQuery.LAYER_HERO)
	assert_bool(hits.has(inside)).is_true()
	assert_bool(hits.has(outside)).is_false()


func test_registry_one_hit_per_target() -> void:
	var reg := HitRegistry.new()
	var n: Node = auto_free(Node.new())
	assert_bool(reg.try_register(n)).is_true()
	assert_bool(reg.try_register(n)).is_false()
	reg.reset()
	assert_bool(reg.try_register(n)).is_true()
