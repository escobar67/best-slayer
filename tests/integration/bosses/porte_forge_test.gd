extends GdUnitTestSuite
## Apparition C2 du Contremaître dans la Cour (porte de forge au fond de la galerie est, 2026-12-10) : il apparaît
## devant la porte, la caméra la vise pendant les coups, la porte est enfoncée, le modèle sort puis retrouve sa place.

const SCENE := "res://src/levels/arena/arena.tscn"
const BossFocus := preload("res://src/gameplay/camera/boss_focus.gd")

var arena: Node3D


func before_test() -> void:
	MatchSettings.mutators = "off"
	MatchSettings.practice = true
	arena = (load(SCENE) as PackedScene).instantiate()
	add_child(arena)
	for i in 3:
		await get_tree().physics_frame


func after_test() -> void:
	MatchSettings.practice = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _wait(seconds: float) -> void:
	for i in ceili(seconds * Engine.physics_ticks_per_second):
		await get_tree().physics_frame


func test_contremaitre_breaks_through_the_forge_door() -> void:
	# Arrange
	var doors := get_tree().get_nodes_in_group(&"boss_door")
	assert_int(doors.size()).override_failure_message("la Cour n'a pas de porte de forge").is_equal(1)
	var door := doors[0] as Node3D
	var waves := arena.get_node("WaveManager")
	# Act
	waves.call("practice_spawn_boss", "contremaitre")
	var boss := waves.get("boss") as Node3D
	await get_tree().process_frame
	await get_tree().process_frame
	# Assert : il se tient devant la porte, dans la cour (en deçà du mur de collision)
	var exit: Vector3 = door.call("exit_point", float(door.get("exit_m")))
	assert_float(Vector2(boss.global_position.x - exit.x, boss.global_position.z - exit.z).length()).is_less(0.6)
	assert_float(Vector2(boss.global_position.x, boss.global_position.z).length()).is_less(30.0)
	var arrival := boss.find_child("Arrival", true, false)
	assert_object(arrival).is_not_null()
	var model := arrival.get_parent() as Node3D
	assert_bool(arrival.has_method("clip_request")).is_true()
	# pendant les coups, la caméra vise la porte et cadre serré
	await _wait(1.2)
	var aim := BossFocus.aim_point(boss, {})
	assert_float(aim.distance_to(door.call("focus_point"))).is_less(0.01)
	assert_bool(bool(door.get("broken"))).is_false()
	# le dernier coup enfonce la porte ; le modèle est encore derrière, il sort ensuite
	await _wait(2.0)
	assert_bool(bool(door.get("broken"))).is_true()
	var intro := float((boss.get("boss") as Dictionary)["intro_time"])
	await _wait(intro - 3.2 + 0.3)
	assert_int(int(boss.get("state"))).is_not_equal(0)
	assert_bool(boss.has_meta(&"intro_focus")).is_false()
	assert_bool(model.transform.is_equal_approx(arrival.get("_rest"))) \
			.override_failure_message("le modèle n'a pas retrouvé son repère").is_true()


func test_practice_repairs_the_door_for_the_next_summon() -> void:
	# Arrange
	var door := get_tree().get_nodes_in_group(&"boss_door")[0] as Node3D
	var waves := arena.get_node("WaveManager")
	waves.call("practice_spawn_boss", "contremaitre")
	await _wait(3.4)
	assert_bool(bool(door.get("broken"))).is_true()
	# Act
	waves.call("practice_spawn_boss", "contremaitre")
	await get_tree().process_frame
	# Assert : l'entrée complète se rejoue
	assert_bool(bool(door.get("broken"))).is_false()


func test_other_bosses_still_rise_from_the_ground() -> void:
	# Arrange
	var waves := arena.get_node("WaveManager")
	# Act
	# la Mère-Crachat saute (M2), l'Astrarique sort d'une Faille (A2), le Recycleur s'assemble de ses morceaux (R1)
	waves.call("practice_spawn_boss", "grand_recycleur")
	var boss := waves.get("boss") as Node3D
	await get_tree().process_frame
	await get_tree().process_frame
	# Assert
	var arrival := boss.find_child("Arrival", true, false)
	assert_object(arrival).is_not_null()
	assert_str(arrival.get_script().resource_path).not_contains("boss_door_arrival")


func test_contremaitre_blows_stop_on_the_closed_door() -> void:
	# Arrange : retour de Juan David (2026-12-12) « quand il frappe la porte, ça passe à travers » (modèle ×1,5)
	var door := get_tree().get_nodes_in_group(&"boss_door")[0] as Node3D
	var waves := arena.get_node("WaveManager")
	waves.call("practice_spawn_boss", "contremaitre")
	var boss := waves.get("boss") as Node3D
	var hits: Array = ((boss.get("boss") as Dictionary)["arrival"] as Dictionary)["hits"]
	var burst_t := float((hits[hits.size() - 1] as Array)[0])
	var to_door := Transform3D(door.global_basis.orthonormalized(), door.global_position).affine_inverse()
	var reach := -INF
	# Act : avancée maximale des os du modèle (repère de la porte, + = côté arène) tant que la porte tient
	var elapsed := 0.0
	while elapsed < burst_t - 0.05:
		await get_tree().physics_frame
		elapsed += 1.0 / Engine.physics_ticks_per_second
		for s: Node in boss.find_children("*", "Skeleton3D", true, false):
			var sk := s as Skeleton3D
			for b in sk.get_bone_count():
				reach = maxf(reach, (to_door * (sk.global_transform * sk.get_bone_global_pose(b).origin)).z)
	# Assert : les mains (et le pilon qui les dépasse) restent derrière le fer
	assert_float(reach).override_failure_message("os à %.2f m de la porte (côté arène si > 0)" % reach) \
			.is_less(-1.2)
