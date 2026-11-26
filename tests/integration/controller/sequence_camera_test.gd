extends GdUnitTestSuite
## Caméras de séquence (2026-11-25, GDD Feedback & juice R-F8, ADR-0017) dans la vraie arène : le plan d'arrivée
## rend l'image à la caméra de jeu par un raccord exact AU tick où le verrou des commandes s'achève ; options
## Désactivé et Réduit ; arrivée passée ; mort tenue puis relève ; un allié ne déclenche aucun plan local.

const Rng := preload("res://src/core/rng.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")

var arena: Node
var player: Node3D
var _saved_mode: Variant
var _saved_hero: Variant


func before_test() -> void:
	Rng.authority_override = -1
	_saved_mode = Settings.gameplay.get("cinematic_camera", "full")
	_saved_hero = MatchSettings.hero
	Settings.gameplay["cinematic_camera"] = "full"


func after_test() -> void:
	Settings.gameplay["cinematic_camera"] = _saved_mode
	MatchSettings.hero = _saved_hero
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _start(hero_id: String) -> void:
	MatchSettings.hero = hero_id
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	for i in 3:
		await get_tree().physics_frame
	player = get_tree().get_first_node_in_group("player") as Node3D
	player.set("hub_mode", true)   # rien ne le touche pendant le test
	await get_tree().process_frame


func _seq() -> Node:
	return player.get_node("SequenceCamera")


func _view_camera() -> Camera3D:
	return player.get_viewport().get_camera_3d()


## Sonde exécutée AVANT tous les `_process` de chaque image : note l'image où le verrou est tombé à 0.
class LockProbe extends Node:
	var hero: Node
	var zero_frame := -1
	var frames_with_lock := 0
	var seq_current_while_locked := 0

	func _ready() -> void:
		process_priority = -1000

	func _process(_d: float) -> void:
		var ticks := int(hero.call("entrance_lock_ticks"))
		if ticks > 0:
			frames_with_lock += 1
			var cam := get_viewport().get_camera_3d()
			if cam != null and cam.name == "SequenceCam":
				seq_current_while_locked += 1
		elif zero_frame < 0:
			zero_frame = Engine.get_process_frames()


func test_arrival_hands_the_view_back_exactly_on_the_lock_tick_with_a_seamless_match() -> void:
	await _start("fantassin")
	var probe := LockProbe.new()
	probe.hero = player
	add_child(probe)
	var released := {}
	_seq().connect("shot_released", func(phase: String) -> void:
		var a: Camera3D = _seq().get("cam")
		var b: Camera3D = player.get("camera")
		released["phase"] = phase
		released["frame"] = Engine.get_process_frames()
		released["lock"] = int(player.call("entrance_lock_ticks"))
		released["dpos"] = a.global_position.distance_to(b.global_position)
		released["dang"] = rad_to_deg(a.global_basis.get_rotation_quaternion().angle_to(b.global_basis.get_rotation_quaternion()))
		released["dfov"] = absf(a.fov - b.fov))
	player.call("begin_entrance")
	await get_tree().process_frame
	assert_str(_view_camera().name).is_equal("SequenceCam")
	var guard := 0
	while released.is_empty() and guard < 400:
		await get_tree().process_frame
		guard += 1
	assert_dict(released).is_not_empty()
	assert_str(str(released["phase"])).is_equal("arrival")
	assert_int(int(released["lock"])).is_equal(0)
	assert_int(int(released["frame"])).override_failure_message("image du rendu %s, verrou fini à %s" % [released["frame"],
		probe.zero_frame]).is_equal(probe.zero_frame)
	assert_int(probe.seq_current_while_locked).is_equal(probe.frames_with_lock)
	assert_float(float(released["dpos"])).is_less(0.0005)
	assert_float(float(released["dang"])).is_less(0.01)
	assert_float(float(released["dfov"])).is_less(0.001)
	assert_object(_view_camera()).is_same(player.get("camera"))
	probe.queue_free()


## Régression du 2026-11-26 (partie lancée depuis le menu, `capture_entrance.gd partie`) : `MatchServer.start` lance
## l'arrivée dans la même image que l'apparition du héros, avant que la caméra du plan (ajoutée en différé) soit
## dans l'arbre ; le plan était abandonné et l'arrivée se jouait sur la caméra de jeu.
func test_arrival_started_by_the_match_on_the_spawn_frame_still_plays_its_shot() -> void:
	var saved_intro: Variant = MatchSettings.intro
	MatchSettings.intro = true
	MatchSettings.hero = "fantassin"
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	var seen := false
	var guard := 0
	player = null
	while guard < 200 and not seen:
		await get_tree().process_frame
		guard += 1
		if player == null:
			player = get_tree().get_first_node_in_group("player") as Node3D
		var cam := get_viewport().get_camera_3d()
		seen = cam != null and cam.name == "SequenceCam"
	MatchSettings.intro = saved_intro
	assert_object(player).is_not_null()
	assert_bool(seen).override_failure_message("l'arrivée de la partie ne prend jamais la caméra du plan").is_true()


func test_off_mode_keeps_the_game_camera_while_the_hero_sequence_still_plays() -> void:
	Settings.gameplay["cinematic_camera"] = "off"
	await _start("breche")
	player.call("begin_entrance")
	for i in 20:
		await get_tree().process_frame
		assert_object(_view_camera()).is_same(player.get("camera"))
	assert_bool(bool(_seq().call("is_active"))).is_false()
	assert_str(str(player.get_node("HeroEntrance").call("current_phase"))).is_equal("arrival")
	assert_int(int(player.call("entrance_lock_ticks"))).is_greater(0)


func test_reduced_mode_never_orbits_nor_rolls_away_from_the_game_view() -> void:
	Settings.gameplay["cinematic_camera"] = "reduced"
	await _start("fantassin")
	player.call("begin_entrance")
	var game: Camera3D = player.get("camera")
	var worst := 0.0
	var worst_roll := 0.0
	for i in 90:
		await get_tree().process_frame
		if not bool(_seq().call("is_active")):
			break
		var a: Camera3D = _seq().get("cam")
		var fa := Vector2(-a.global_basis.z.x, -a.global_basis.z.z).normalized()
		var fb := Vector2(-game.global_basis.z.x, -game.global_basis.z.z).normalized()
		worst = maxf(worst, rad_to_deg(absf(fa.angle_to(fb))))
		worst_roll = maxf(worst_roll, absf(a.global_basis.x.y))
	assert_float(worst).is_less(25.0)
	assert_float(worst_roll).is_less(0.02)


func test_skipping_the_arrival_shortens_the_lock_and_still_ends_on_the_game_camera() -> void:
	await _start("severe")
	player.call("begin_entrance")
	var full := int(player.call("entrance_lock_ticks"))
	var released := {}
	_seq().connect("shot_released", func(phase: String) -> void: released["lock"] = int(player.call("entrance_lock_ticks")))
	# Après le délai minimal (pas d'appui accidentel), un coup passe l'arrivée
	for i in 40:
		await get_tree().physics_frame
	var queue: Array = player.get("_frame_queue")
	queue.append(InputFrame.make(0, Vector2.ZERO, (player.get_node("CameraPivot") as Node3D).rotation.y, InputFrame.ATTACK))
	await get_tree().physics_frame
	await get_tree().physics_frame
	var left := int(player.call("entrance_lock_ticks"))
	assert_int(left).is_less(full - 40)
	assert_int(left).is_less_equal(20)
	var guard := 0
	while released.is_empty() and guard < 120:
		await get_tree().process_frame
		guard += 1
	assert_int(int(released.get("lock", -1))).is_equal(0)
	assert_object(_view_camera()).is_same(player.get("camera"))
	assert_bool(bool(player.call("_sequence_playing")) and str(player.get_node("HeroEntrance").call("current_phase")) == "arrival") \
		.is_false()


func test_death_holds_above_the_body_then_revive_hands_back_to_the_game_camera() -> void:
	await _start("demain_9")
	player.call("_die")
	await get_tree().process_frame
	assert_str(_view_camera().name).is_equal("SequenceCam")
	for i in 200:
		await get_tree().process_frame
	var cam := _view_camera()
	assert_str(cam.name).is_equal("SequenceCam")   # tenue jusqu'à la relève
	# Vue en plongée au-dessus du corps (jamais de contre-plongée)
	assert_float(cam.global_position.y - player.global_position.y).is_greater(2.5)
	assert_float(-cam.global_basis.z.y).is_less(-0.6)
	player.call("respawn", player.global_position, 1.0, 0.5)
	var guard := 0
	while bool(_seq().call("is_active")) and guard < 200:
		await get_tree().process_frame
		guard += 1
	assert_bool(bool(_seq().call("is_active"))).is_false()
	assert_object(_view_camera()).is_same(player.get("camera"))


func test_an_ally_dying_or_arriving_never_moves_the_local_camera() -> void:
	await _start("fantassin")
	var ally: Node3D = auto_free((load("res://src/gameplay/player/player.tscn") as PackedScene).instantiate())
	ally.set("is_local", false)
	ally.set("use_roster_selection", false)
	ally.set("hero_id", "breche")
	ally.set("hub_mode", true)
	arena.add_child(ally)
	ally.global_position = player.global_position + Vector3(3, 0, 0)
	await get_tree().process_frame
	assert_object(ally.get_node_or_null("SequenceCamera")).is_null()
	var game: Camera3D = player.get("camera")
	ally.call("begin_entrance")
	await get_tree().process_frame
	assert_object(_view_camera()).is_same(game)
	ally.call("_die")
	for i in 30:
		await get_tree().process_frame
		assert_object(_view_camera()).is_same(game)
	assert_bool(bool(_seq().call("is_active"))).is_false()
