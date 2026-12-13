extends GdUnitTestSuite
## Mode Entraînement en vraie arène (2026-12-10, demande de Juan David : voir les boss sans jouer 20 manches) :
## aucune vague ne part, le panneau F1 est là, chaque boss s'invoque et se retire, la fin n'est pas inscrite au profil.

const SCENE := "res://src/levels/arena/arena.tscn"
const PracticeRules := preload("res://src/gameplay/match/practice_rules.gd")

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
	get_tree().paused = false   # « +1 niveau » ouvre l'offre de niveau, qui met le solo en pause
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func test_practice_flag_is_consumed_and_server_knows() -> void:
	var waves := arena.get_node("WaveManager")
	assert_bool(bool(waves.get("practice"))).is_true()
	assert_bool(MatchSettings.practice).is_false()   # la partie suivante sera normale
	assert_bool(bool(arena.get_node("MatchServer").get("practice"))).is_true()
	assert_bool(bool(waves.call("can_suspend"))).is_false()
	assert_object(arena.get_node_or_null("PracticePanel")).is_not_null()


func test_no_wave_starts() -> void:
	var waves := arena.get_node("WaveManager")
	var prep := float((waves.get("cfg") as Dictionary).get("prep_time", 5.0))
	for i in ceili((prep + 1.0) * Engine.physics_ticks_per_second):
		await get_tree().physics_frame
	assert_int(int(waves.get("current_wave"))).is_equal(0)
	assert_int(get_tree().get_nodes_in_group("enemy").size()).is_equal(0)


func test_each_boss_can_be_summoned_and_removed() -> void:
	var waves := arena.get_node("WaveManager")
	for id: String in PracticeRules.BOSS_ORDER:
		waves.call("practice_spawn_boss", id)
		await get_tree().physics_frame
		var alive := get_tree().get_nodes_in_group("boss").filter(
				func(b: Node) -> bool: return is_instance_valid(b) and not bool(b.get("is_dead")))
		assert_int(alive.size()).override_failure_message("boss non invoqué : " + id).is_equal(1)
		assert_str((alive[0] as Node).scene_file_path).is_equal(PracticeRules.boss_scene(id))
	waves.call("practice_clear_boss")
	await get_tree().physics_frame
	var alive := get_tree().get_nodes_in_group("boss").filter(
			func(b: Node) -> bool: return is_instance_valid(b) and not bool(b.get("is_dead")))
	assert_int(alive.size()).is_equal(0)
	assert_bool(bool(waves.get("game_over"))).is_false()


func test_panel_cheats_reach_the_hero() -> void:
	var panel := arena.get_node("PracticePanel")
	var hero := arena.get_node("Player")
	var base := float(hero.call("stat", "damage_mult"))
	(panel.find_child("Damage", true, false) as Button).pressed.emit()
	assert_float(float(hero.call("stat", "damage_mult"))).is_equal_approx(base * 3.0, 0.001)
	(panel.find_child("Invincible", true, false) as Button).pressed.emit()
	assert_bool(bool(hero.call("is_invulnerable"))).is_true()
	var level := int(hero.get("level"))
	(panel.find_child("LevelUp", true, false) as Button).pressed.emit()
	assert_int(int(hero.get("level"))).is_equal(level + 1)
