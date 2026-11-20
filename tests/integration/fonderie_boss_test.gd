extends GdUnitTestSuite

const Combat := preload("res://src/gameplay/combat/combat.gd")
const Fonderie := preload("res://src/levels/fonderie/fonderie_test.tscn")
const MereCrachat := preload("res://src/gameplay/bosses/mere_crachat.tscn")
const Recycleur := preload("res://src/gameplay/bosses/grand_recycleur.tscn")

var arena: Node3D


func before_test() -> void:
	arena = Fonderie.instantiate()
	arena.set("spawn_tank", false)
	add_child(arena)


func after_test() -> void:
	arena.queue_free()
	await get_tree().process_frame



func test_phase_threshold_waits_for_stun_to_finish() -> void:
	arena._spawn_test_boss(Recycleur)
	var boss = get_tree().get_first_node_in_group("boss")
	boss.set_physics_process(false)
	boss._enter(boss.State.STUNNED)
	var threshold: float = boss.max_health * boss.phase_thresholds()[0]
	Combat.hit(boss, boss.max_health, Vector3.ZERO, 0.0, {"team": "hero"})
	assert_float(boss.health).is_equal(threshold)
	assert_int(boss.phase).is_equal(1)
	assert_int(boss.state).is_equal(boss.State.STUNNED)
	boss._think(float(boss.stagger_cfg["stun_time"]))
	assert_int(boss.phase).is_equal(2)
	assert_int(boss.state).is_equal(boss.State.TRANSITION)
	assert_float(boss.stagger).is_equal(0.0)



func test_recycleur_death_removes_edge_grinders() -> void:
	arena._spawn_test_boss(Recycleur)
	var boss = get_tree().get_first_node_in_group("boss")
	boss.set_physics_process(false)
	for expected_phase in [2, 3]:
		boss._enter(boss.State.CHOOSE)
		Combat.hit(boss, boss.max_health, Vector3.ZERO, 0.0, {"team": "hero"})
		assert_int(boss.phase).is_equal(expected_phase)
	var edges: Array = boss._edges.duplicate()
	assert_int(edges.size()).is_equal(4)
	var first: MeshInstance3D = edges[0]
	var half_width := (first.mesh as BoxMesh).size.z * 0.5
	assert_float(first.global_position.z - half_width).is_equal(boss._grinder_inner_edge())
	assert_float(first.global_position.z + half_width).is_equal(arena.HALF)
	boss._enter(boss.State.CHOOSE)
	Combat.hit(boss, boss.max_health, Vector3.ZERO, 0.0, {"team": "hero"})
	assert_bool(boss.is_dead).is_true()
	await get_tree().process_frame
	for edge in edges:
		assert_bool(is_instance_valid(edge)).is_false()


func test_rear_blade_gives_more_stagger_and_windup_preserves_it() -> void:
	arena._spawn_test_boss(Recycleur)
	var boss = get_tree().get_first_node_in_group("boss")
	boss.set_physics_process(false)
	boss._enter(boss.State.CHOOSE)
	var front: Vector3 = boss.forward().normalized()
	var origin: Vector3 = boss.global_position
	var health_updates := []
	boss.boss_health_changed.connect(func(current: float, _maximum: float) -> void:
		health_updates.append(current))
	Combat.hit(boss, 10.0, origin + front, 0.0, {"team": "hero", "tag": "blade"})
	assert_float(boss.stagger).is_equal(3.0)
	Combat.hit(boss, 10.0, origin - front, 0.0, {"team": "hero", "tag": "blade"})
	assert_float(boss.stagger).is_equal(9.0)
	assert_int(health_updates.size()).is_equal(2)
	assert_float(health_updates.back()).is_equal(boss.health)
	boss._begin_attack("press")
	boss._think(0.1)
	assert_float(boss.stagger).is_equal(9.0)
