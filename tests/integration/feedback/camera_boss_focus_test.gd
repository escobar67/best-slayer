extends GdUnitTestSuite
## Caméra verrouillée sur le boss pendant son apparition, en vraie arène (2026-12-10, demande de Juan David : « tous les
## boss, en jeu ou en practice tool ») : pendant l'entrée, les gestes du joueur ne tournent plus la caméra et elle se
## tourne vers le boss ; dès que le boss est apparu, le joueur reprend la main.

const GameData := preload("res://src/core/game_data.gd")
const SCENE := "res://src/levels/arena/arena.tscn"
const PracticeRules := preload("res://src/gameplay/match/practice_rules.gd")
const BossFocus := preload("res://src/gameplay/camera/boss_focus.gd")

var arena: Node3D


func _open(practice: bool) -> void:
	MatchSettings.mutators = "off"
	MatchSettings.practice = practice
	arena = (load(SCENE) as PackedScene).instantiate()
	add_child(arena)
	for i in 3:
		await get_tree().physics_frame


func after_test() -> void:
	MatchSettings.practice = false
	get_tree().paused = false
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


## Écart de lacet (rad) entre le regard de la caméra et la direction du boss.
func _yaw_error(hero: Node3D, boss: Node3D) -> float:
	var pivot := hero.get("pivot") as Node3D
	# point visé par la règle : le boss, ou la porte de forge pendant les coups du Contremaître
	var aim := BossFocus.aim_point(boss, GameData.get_domain("feedback").get("boss_focus", {}))
	var ang := BossFocus.look_angles(pivot.global_position, aim)
	return absf(wrapf(ang.x - pivot.global_rotation.y, -PI, PI))


func _check_lock(boss: Node3D) -> void:
	var hero := arena.get_node("Player") as Node3D
	var pivot := hero.get("pivot") as Node3D
	# Regard tourné à l'opposé du boss avant son entrée
	await get_tree().physics_frame
	assert_int(int(boss.get("state"))).is_equal(0)
	var rig: Node = hero.get("_cam_rig")
	assert_bool(bool(rig.call("focus_locked"))).is_true()
	var before := pivot.rotation.y
	hero.call("_rotate_camera", 1.0, 0.0)   # geste du joueur pendant l'entrée : ignoré
	assert_float(pivot.rotation.y).is_equal(before)
	for i in 90:
		await get_tree().physics_frame
	assert_float(_yaw_error(hero, boss)).override_failure_message("la caméra ne regarde pas le boss").is_less(0.15)
	# Fin de l'entrée : le joueur reprend la main
	var intro := float((boss.get("boss") as Dictionary).get("intro_time", 4.0))
	for i in ceili((intro + 0.6) * Engine.physics_ticks_per_second):
		await get_tree().physics_frame
		if not bool(rig.call("focus_locked")):
			break
	assert_bool(bool(rig.call("focus_locked"))).is_false()
	assert_int(int(boss.get("state"))).is_not_equal(0)
	before = pivot.rotation.y
	hero.call("_rotate_camera", 0.5, 0.0)
	assert_float(pivot.rotation.y).is_equal_approx(before + 0.5, 0.0001)


func test_practice_boss_locks_camera_during_its_entrance() -> void:
	await _open(true)
	var hero := arena.get_node("Player") as Node3D
	var waves := arena.get_node("WaveManager")
	waves.call("practice_spawn_boss", PracticeRules.BOSS_ORDER[0])
	var boss := waves.get("boss") as Node3D
	# Caméra tournée dos au boss
	var pivot := hero.get("pivot") as Node3D
	pivot.rotation.y = BossFocus.look_angles(pivot.global_position, boss.global_position).x + PI
	await _check_lock(boss)


func test_run_boss_locks_camera_during_its_entrance() -> void:
	await _open(false)
	var waves := arena.get_node("WaveManager")
	waves.call("_spawn_boss", PracticeRules.BOSS_ORDER[1], 1.0, 1.0)
	await _check_lock(waves.get("boss") as Node3D)
