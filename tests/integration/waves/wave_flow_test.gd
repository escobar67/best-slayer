extends GdUnitTestSuite
## Story vagues-006 — GDD Vagues & apparitions : R8 (annonces), R6/R10 (fin de vague, survivants),
## R11 (arrêt pour le boss). CA-08, CA-09, CA-10. Arène réelle, MatchServer à 60 Hz.

var arena: Node
var wm: Node3D
var server: Node
var announces: Array = []
var spawned: Array = []


func before_test() -> void:
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	wm = arena.get_node("WaveManager") as Node3D
	server = arena.get_node("MatchServer")
	announces = []
	spawned = []
	wm.connect("spawn_announced", func(entry: Dictionary, pos: Vector3) -> void:
		announces.append({"tick": int(server.tick), "pos": pos, "type": entry["type"]}))
	wm.connect("enemy_spawned", func(enemy: Node3D) -> void:
		spawned.append({"tick": int(server.tick), "pos": enemy.global_position, "enemy": enemy}))


func after_test() -> void:
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _frames(n: int) -> void:
	for i in n:
		await get_tree().physics_frame


func _marker_ticks() -> int:
	return roundi(float((wm.get("cfg") as Dictionary)["marker_time"]) * 60.0)


func _alive() -> int:
	return get_tree().get_nodes_in_group("enemy").size()


func test_every_enemy_appears_marker_ticks_after_its_circle() -> void:
	wm.call("_start_next_wave")
	await _frames(100)
	assert_int(spawned.size()).is_greater(0)
	assert_int(_marker_ticks()).is_equal(36)
	var unmatched := 0
	for s: Dictionary in spawned:
		var found := false
		for a: Dictionary in announces:
			var p: Vector3 = a["pos"]
			var q: Vector3 = s["pos"]
			if Vector2(p.x - q.x, p.z - q.z).length() < 0.05 and int(s["tick"]) - int(a["tick"]) == _marker_ticks():
				found = true
				break
		if not found:
			unmatched += 1
	assert_int(unmatched).is_equal(0)


func test_wave_timeout_cancels_queue_survivors_stay_and_count_in_cap() -> void:
	wm.call("_start_next_wave")
	await _frames(90)
	var survivors := _alive()
	assert_int(survivors).is_greater(0)
	wm.set("_phase_time", float((wm.get("cfg") as Dictionary)["wave_duration"]))
	await _frames(1)
	assert_int(int(server.phase)).is_equal(2)  # BREAK
	assert_array(wm.get("_queue")).is_empty()
	await _frames(40)  # les cercles déjà posés se résolvent
	var before_next := _alive()
	assert_int(before_next).is_greater_equal(survivors)
	wm.call("_start_next_wave")
	for i in 60:
		await _frames(1)
		var pending: Array = wm.get("_announced")
		assert_int(_alive() + pending.size()).is_less_equal(int(wm.call("max_alive")))


func test_survivors_of_previous_wave_do_not_block_clear() -> void:
	wm.call("_start_next_wave")
	await _frames(90)
	wm.set("_phase_time", float((wm.get("cfg") as Dictionary)["wave_duration"]))
	await _frames(40)
	var leftovers := _alive()
	assert_int(leftovers).is_greater(0)
	wm.call("_start_next_wave")
	(wm.get("_queue") as Array).clear()  # vague 2 vide : seuls les survivants de la vague 1 sont là
	await _frames(2)
	assert_int(int(server.phase)).is_equal(2)  # BREAK : vague 2 terminée au nettoyage
	assert_int(_alive()).is_equal(leftovers)


func test_boss_cancels_queue_and_circles_until_death_then_break_and_normal_wave() -> void:
	wm.call("_start_next_wave")
	await _frames(45)
	wm.call("_start_mid_boss")
	assert_array(wm.get("_queue")).is_empty()
	assert_array(wm.get("_announced")).is_empty()
	var announced_at_boss := announces.size()
	var spawned_at_boss := spawned.size()
	await _frames(60)
	assert_int(announces.size()).is_equal(announced_at_boss)
	assert_int(spawned.size()).is_equal(spawned_at_boss)
	var boss: Node3D = wm.get("boss")
	assert_object(boss).is_not_null()
	boss.call("_die", true)
	await get_tree().process_frame
	var offer := arena.get_node("LevelUpUI")
	offer.set("_is_unlocked", true)
	offer.call("_pick", 0)
	get_tree().paused = false  # l'offre de boss met le jeu en pause : on la ferme pour la suite du test
	assert_int(int(server.phase)).is_equal(2)  # BREAK
	assert_bool(bool(wm.get("_next_wave_after_boss"))).is_true()
	var wave_before: int = wm.get("current_wave")
	wm.set("_phase_time", float((wm.get("cfg") as Dictionary)["break_time"]))
	await _frames(2)
	assert_int(int(wm.get("current_wave"))).is_equal(wave_before + 1)
	assert_str(str(wm.get("current_special"))).is_empty()
