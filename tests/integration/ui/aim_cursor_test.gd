extends GdUnitTestSuite
## Viseur dans l'arène (viseur fixe type AAA, décision de Juan David du 2026-12-02) : au centre exact de l'écran quelle
## que soit la caméra, la visée du héros suit son tangage, et il disparaît quand l'option est coupée ou au K.O.

const AimModel := preload("res://src/ui/aim_cursor_model.gd")
const GameData_ := preload("res://src/core/game_data.gd")

var arena: Node
var player: Node3D
var _saved_gameplay := {}
var _saved_hero := ""


func _start(hero_id: String) -> void:
	_saved_hero = MatchSettings.hero
	MatchSettings.hero = hero_id
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	player = Feedback.local_hero_near(arena.get_node("HUD"))


func before_test() -> void:
	_saved_gameplay = Settings.gameplay.duplicate()
	Settings.gameplay["aim_cursor"] = true


func after_test() -> void:
	Settings.gameplay = _saved_gameplay
	if _saved_hero != "":
		MatchSettings.hero = _saved_hero
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _cursor() -> Control:
	for n in arena.find_children("AimCursor", "Control", true, false):
		return n as Control
	return null


## Force la caméra du héros (une arrivée cinématique peut tenir la caméra au démarrage) puis laisse le fondu finir.
func _settle(frames: int = 20) -> void:
	(player.get("camera") as Camera3D).make_current()
	for i in frames:
		await get_tree().process_frame
	await _wait(0.4)


## Attend en temps réel : sans écran, les images s'enchaînent en quelques millisecondes et le fondu (0,15 s) dure
## alors bien plus que 20 images.
func _wait(seconds: float) -> void:
	await get_tree().create_timer(seconds, true, false, true).timeout


func test_crosshair_is_fixed_at_the_screen_center() -> void:
	# Arrange
	await _start("fantassin")
	var cursor := _cursor()
	assert_object(cursor).is_not_null()
	# Act : le héros a fini de se poser, puis la caméra tourne
	await _settle(60)
	var before: Vector2 = cursor.call("screen_position")
	(player.get("pivot") as Node3D).rotation.y += 0.8
	await _wait(0.2)
	# Assert : visible, et toujours au centre exact de l'écran (viseur fixe, décision du 2026-12-02)
	assert_bool(bool(cursor.call("wanted"))).is_true()
	assert_float(float(cursor.call("shown_alpha"))).is_greater(0.5)
	var center := cursor.get_viewport().get_visible_rect().size * 0.5
	assert_vector(before).is_equal(center)
	assert_vector(cursor.call("screen_position") as Vector2).is_equal(center)


func test_looking_up_aims_the_hero_upward_and_looking_down_aims_lower() -> void:
	# Arrange
	await _start("severe")
	await _settle()
	var arm := player.get("spring_arm") as Node3D
	# Act : caméra levée au maximum, puis baissée
	arm.rotation.x = deg_to_rad(30.0)
	await get_tree().physics_frame
	await get_tree().physics_frame
	var up := float(player.get("aim_pitch"))
	arm.rotation.x = deg_to_rad(-30.0)
	await get_tree().physics_frame
	await get_tree().physics_frame
	var down := float(player.get("aim_pitch"))
	# Assert : la visée du héros suit le viseur en hauteur
	assert_float(up).is_greater(deg_to_rad(15.0))
	assert_float(down).is_less(deg_to_rad(-5.0))


func test_cursor_hides_when_option_is_off() -> void:
	# Arrange
	await _start("fantassin")
	await _settle()
	# Act
	Settings.gameplay["aim_cursor"] = false
	await _wait(0.4)
	# Assert
	assert_float(float(_cursor().call("shown_alpha"))).is_equal(0.0)


func test_cursor_hides_when_another_camera_takes_over() -> void:
	# Arrange : un plan cinématique (arrivée, mort) pose sa propre caméra
	await _start("fantassin")
	await _settle()
	var other := Camera3D.new()
	arena.add_child(other)
	# Act
	other.make_current()
	await _wait(0.4)
	# Assert
	assert_bool(bool(_cursor().call("wanted"))).is_false()
	assert_float(float(_cursor().call("shown_alpha"))).is_equal(0.0)


func test_breche_preview_gives_convergence_and_finisher_after_two_hits() -> void:
	# Arrange
	await _start("breche")
	await _settle(2)
	# Act : état « deuxième coup donné, fenêtre de combo ouverte »
	player.set("_combo_step", 1)
	(player.get("_attack_runner") as RefCounted).set("combo_window_left", 10)
	var p: Dictionary = player.call("aim_preview")
	# Assert : le prochain coup est le finisher, les remparts convergent au point des données de Brèche
	var convergence := float(GameData_.get_domain("hero_breche")["attack"]["convergence"])
	assert_int(int(p["step"])).is_equal(2)
	assert_bool(bool(p["finisher"])).is_true()
	assert_float(float(p["convergence"])).is_equal_approx(convergence, 0.01)


func test_preview_starts_a_new_combo_when_window_is_closed() -> void:
	# Arrange
	await _start("demain_9")
	await _settle(2)
	# Act
	player.set("_combo_step", 1)
	(player.get("_attack_runner") as RefCounted).set("combo_window_left", 0)
	var p: Dictionary = player.call("aim_preview")
	# Assert
	assert_int(int(p["step"])).is_equal(0)
	assert_bool(bool(p["finisher"])).is_false()


func test_preview_never_changes_the_combo() -> void:
	# Arrange
	await _start("fantassin")
	await _settle(2)
	player.set("_combo_step", 1)
	(player.get("_attack_runner") as RefCounted).set("combo_window_left", 10)
	# Act
	for i in 5:
		player.call("aim_preview")
	# Assert : lecture seule
	assert_int(int(player.get("_combo_step"))).is_equal(1)
	assert_int(int((player.get("_attack_runner") as RefCounted).get("combo_window_left"))).is_equal(10)


## Relecture G1 : clic, clic, pause, clic ouvre le finisher « pause » (Moulinet) alors que la fenêtre de combo est
## refermée ; le curseur doit déjà l'annoncer.
func test_preview_announces_pause_finisher() -> void:
	# Arrange : 2e coup fini, fenêtre refermée, pause en cours dans la plage du finisher « pause »
	await _start("fantassin")
	await _settle(2)
	var pause: Dictionary = GameData_.get_domain("hero_fantassin")["combos"]["pause_finisher"]
	player.set("_combo_step", 1)
	(player.get("_attack_runner") as RefCounted).set("combo_window_left", 0)
	player.set("_pause_ready", true)
	(player.get("_moves") as RefCounted).set("idle_ticks", int(pause["pause_min"]) + 1)
	# Act
	var p: Dictionary = player.call("aim_preview")
	# Assert
	assert_int(int(p["step"])).is_equal(2)
	assert_bool(bool(p["finisher"])).is_true()


func test_severe_preview_follows_her_crescents() -> void:
	# Arrange
	await _start("severe")
	await _settle(2)
	var crescents: Object = (player.get("_roster_kit") as Object).get("crescents")
	# Act
	var p: Dictionary = player.call("aim_preview")
	# Assert : le prochain coup est celui du prochain croissant à lancer
	assert_int(int(p["step"])).is_equal(int(crescents.call("next_step")))


## Retour de Juan David du 2026-12-02 : « il devrait faire cet effet de visé uniquement si un ennemi est à portée ».
## Un Tank dans l'axe du viseur : hors de portée du coup de base, pas de coins ; à portée, les coins apparaissent.
func test_target_corners_only_when_the_enemy_is_within_reach() -> void:
	# Arrange
	await _start("fantassin")
	arena.get_node("WaveManager").set_physics_process(false)
	await _settle(30)
	var cursor := _cursor()
	var cam := player.get("camera") as Camera3D
	# Caméra à l'horizontale : le rayon du viseur ne rencontre pas le sol avant l'ennemi lointain
	var arm := player.get("spring_arm") as Node3D
	arm.rotation.x += asin(cam.global_basis.z.y)
	await _wait(0.1)
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var reach := float((player.call("aim_preview") as Dictionary)["reach"])
	var tank := (load("res://src/gameplay/enemies/tank.tscn") as PackedScene).instantiate() as Node3D
	tank.set("health_multiplier", 60.0)
	arena.add_child(tank)
	# Dans l'axe du viseur : la caméra est décalée au-dessus de l'épaule, le centre de l'écran aussi
	var side := (cam.global_position - player.global_position).dot(fwd.cross(Vector3.UP))
	var axis := player.global_position + fwd.cross(Vector3.UP) * side
	axis.y = cam.global_position.y - 1.0   # le rayon passe à 1 m au-dessus de ses pieds
	# Act : loin devant le héros
	tank.global_position = axis + fwd * (reach + 8.0)
	await get_tree().physics_frame
	tank.set_physics_process(false)
	await _wait(0.3)
	var far_target := bool(cursor.call("on_target"))
	# Act : collé devant le héros
	tank.global_position = axis + fwd * (reach * 0.6)
	await get_tree().physics_frame
	await _wait(0.3)
	var near_target := bool(cursor.call("on_target"))
	# Assert
	assert_bool(far_target).is_false()
	assert_bool(near_target).is_true()
