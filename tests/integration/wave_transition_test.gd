extends GdUnitTestSuite

const GameData := preload("res://src/core/game_data.gd")
const Arena := preload("res://src/levels/arena/arena.tscn")
const Director := preload("res://src/gameplay/waves/wave_manager.gd")
const Enemy := preload("res://src/gameplay/enemies/enemy.tscn")
const ENTRY := {"type": "faucheur", "elite": false}
const SPAWN_POINT := Vector3(10.0, 0.0, 10.0)

var arena: Node3D
var director: Director


func before_test() -> void:
	Settings.gameplay["offer_reserve"] = false   # ce test couvre l'ouverture immédiate du solo (la réserve est testée à part)
	var previous_mode := MatchSettings.mode
	MatchSettings.mode = "complete"
	arena = Arena.instantiate()
	add_child(arena)
	MatchSettings.mode = previous_mode
	director = arena.get_node("WaveManager")
	director.cfg = director.cfg.duplicate()
	director.cfg["marker_time"] = 0.08
	await get_tree().physics_frame
	if director.rift:
		director.rift.cfg = {}   # pas de Faille ici : elle allongerait la pause selon la graine (testée à part)


func after_test() -> void:
	get_tree().paused = false
	arena.queue_free()
	await get_tree().process_frame


func _warn_spawn(wave: int) -> void:
	director.current_wave = wave
	director._enter(Director.Phase.WAVE)
	director._spawn_with_marker(ENTRY, SPAWN_POINT)


func test_spawn_marker_finishes_during_an_active_wave() -> void:
	_warn_spawn(1)
	assert_array(get_tree().get_nodes_in_group("enemy")).is_empty()
	await get_tree().create_timer(0.2).timeout
	assert_int(get_tree().get_nodes_in_group("enemy").size()).is_equal(1)


func test_wave_timeout_cancels_warning_and_keeps_live_enemies() -> void:
	var survivor := Enemy.instantiate() as Node3D
	survivor.position = SPAWN_POINT
	arena.add_child(survivor)
	survivor.set_physics_process(false)
	_warn_spawn(1)
	director._phase_time = float(director.cfg["wave_duration"])
	await get_tree().create_timer(0.2).timeout
	assert_int(director.phase).is_equal(Director.Phase.BREAK)
	assert_array(director._spawn_markers).is_empty()
	assert_array(get_tree().get_nodes_in_group("enemy")).is_equal([survivor])


func test_mid_boss_cancels_wave_and_next_wave_is_normal() -> void:
	_warn_spawn(8)
	director._queue.append(ENTRY)
	director._normal_streak = 5
	director.server.tick = 600 * 60
	await get_tree().create_timer(0.2).timeout
	assert_int(director.phase).is_equal(Director.Phase.BOSS)
	assert_array(director._queue).is_empty()
	assert_array(director._spawn_markers).is_empty()
	assert_array(get_tree().get_nodes_in_group("enemy")).is_equal([director.boss])

	director.boss.call("_die")
	assert_int(director.phase).is_equal(Director.Phase.BREAK)
	var offer := arena.get_node("LevelUpUI")
	# L'offre attend que la dépouille s'écrase (feedback.json > boss_death > offer_delay_s)
	var wait := float(GameData.get_domain("feedback").get("boss_death", {}).get("offer_delay_s", 0.0))
	await get_tree().create_timer(wait + 0.1).timeout
	await get_tree().process_frame
	assert_bool(offer.get("_boss_offer")).is_true()
	assert_int(director.current_wave).is_equal(8)
	# Simule un choix sur la récompense affichée.
	offer.set("_is_unlocked", true)
	offer.call("_pick", 0)
	assert_bool(get_tree().paused).is_false()
	director._phase_time = float(director.cfg["break_time"])
	await get_tree().physics_frame
	await get_tree().physics_frame
	assert_int(director.current_wave).is_equal(9)
	assert_int(director.phase).is_equal(Director.Phase.WAVE)
	assert_str(director.current_special).is_empty()


func test_final_boss_and_victory_cancel_pending_wave_announcements() -> void:
	_warn_spawn(20)
	director.special_wave.emit("ANCIENNE VAGUE", "")
	director._start_final_boss()
	await get_tree().create_timer(0.2).timeout
	assert_array(get_tree().get_nodes_in_group("enemy")).is_equal([director.boss])
	director.boss.call("_die")
	await get_tree().create_timer(1.6).timeout
	assert_str(director.server.result).is_equal("won")
	# Story hud-006 : la victoire s'affiche sur l'écran de fin ; aucune annonce en attente ne reste visible
	var end_screen: Control = arena.get_node("HUD").get("end_screen")
	assert_str((end_screen.get("title_label") as Label).text).is_equal("VICTOIRE")
	assert_float((arena.get_node("HUD/Banner") as Control).modulate.a).is_equal(0.0)


func test_wave_twenty_leads_to_recycleur_even_before_the_deadline() -> void:
	_warn_spawn(20)
	director.server.tick = 876 * 60
	director._phase_time = float(director.cfg["wave_duration"])
	await get_tree().physics_frame
	assert_int(director.phase).is_equal(Director.Phase.WAVE)
	director.server.tick = 1620 * 60
	await get_tree().physics_frame
	assert_int(director.phase).is_equal(Director.Phase.WAVE)
	director.server.tick = 876 * 60
	director._cancel_spawns()
	for enemy in get_tree().get_nodes_in_group("enemy"):
		enemy.queue_free()
	await get_tree().process_frame
	await get_tree().physics_frame
	assert_int(director.phase).is_equal(Director.Phase.BREAK)
	assert_float(director.final_boss_in()).is_greater(0.0)
	director._phase_time = float(director.cfg["break_time"])
	await get_tree().physics_frame
	await get_tree().physics_frame
	assert_int(director.phase).is_equal(Director.Phase.BOSS)
	assert_str(director.boss.scene_file_path.get_file()).is_equal("grand_recycleur.tscn")
	assert_str(director.server.result).is_empty()
	director.spawn_boss_add("faucheur", Vector3(10, 0, 10))
	await get_tree().create_timer(0.2).timeout
	assert_int(get_tree().get_nodes_in_group("enemy").size()).is_equal(2)
