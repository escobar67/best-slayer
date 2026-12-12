extends GdUnitTestSuite
## Apparition C2 du Contremaître (porte de forge, 2026-12-10) : règles pures et données de la séquence.

const GameData := preload("res://src/core/game_data.gd")
const BossDoorArrival := preload("res://src/vfx/boss_door_arrival.gd")
const ForgeDoor := preload("res://src/levels/forge_door.gd")
const BossFocus := preload("res://src/gameplay/camera/boss_focus.gd")


func _arrival() -> Dictionary:
	return (GameData.get_domain("bosses")["contremaitre"] as Dictionary)["arrival"]


func test_walk_ease_starts_still_and_ends_in_place() -> void:
	# Act / Assert
	assert_float(BossDoorArrival.walk_ease(0.0)).is_equal(0.0)
	assert_float(BossDoorArrival.walk_ease(1.0)).is_equal_approx(1.0, 0.0001)
	assert_float(BossDoorArrival.walk_ease(-1.0)).is_equal(0.0)
	assert_float(BossDoorArrival.walk_ease(2.0)).is_equal_approx(1.0, 0.0001)
	var last := 0.0
	for i in 11:
		var v := BossDoorArrival.walk_ease(i / 10.0)
		assert_float(v).is_greater_equal(last)   # il n'est jamais tiré en arrière
		last = v


func test_three_blows_get_heavier_and_the_last_one_breaks_the_door() -> void:
	# Arrange
	var hits: Array = _arrival()["hits"]
	# Act / Assert : 3 coups (demande de Juan David), chacun plus fort que le précédent, le dernier arrache la porte
	assert_int(hits.size()).is_equal(3)
	for i in range(1, hits.size()):
		var a: Array = hits[i - 1]
		var b: Array = hits[i]
		assert_float(float(b[0])).is_greater(float(a[0]))           # temps
		assert_float(float(b[1])).is_greater_equal(float(a[1]))     # bombement
		assert_float(float(b[5])).is_greater(float(a[5]))           # secousse
		assert_float(float(b[6])).is_greater(float(a[6]))           # kick
	assert_float(float((hits[2] as Array)[2])).is_equal(1.0)        # bombe2 pleine : la barre casse


func test_sequence_fits_inside_the_boss_intro() -> void:
	# Arrange
	var a := _arrival()
	var intro := float((GameData.get_domain("bosses")["contremaitre"] as Dictionary)["intro_time"])
	var hits: Array = a["hits"]
	var walk: Array = a["walk"]
	var broken: Dictionary = a["broken"]
	# Act / Assert : coups, sortie, carte-titre puis fin de l'entrée, dans cet ordre
	assert_float(float((hits[hits.size() - 1] as Array)[0])).is_less(float(walk[0]))   # il sort une fois la porte enfoncée
	assert_float(float(walk[1])).is_greater(float(walk[0]))
	assert_float(float(a["reveal_t"])).is_greater_equal(float(walk[1]))
	assert_float(float(a["reveal_t"])).is_less(intro)
	assert_float(float(broken["reveal_t"])).is_less(intro)
	assert_float(float(a["creak_t"])).is_less(float((hits[2] as Array)[0]))


func test_door_anchor_transform_reads_position_yaw_and_scale() -> void:
	# Act
	var xf := ForgeDoor.anchor_transform({"pos": [2.0, -30.0], "yaw_deg": 90.0, "scale": 0.5})
	# Assert
	assert_vector(xf.origin).is_equal(Vector3(2.0, 0.0, -30.0))
	assert_float(xf.basis.get_scale().x).is_equal_approx(0.5, 0.0001)
	assert_vector(xf.basis.orthonormalized().z).is_equal_approx(Vector3(1, 0, 0), Vector3.ONE * 0.0001)


func test_zoom_frames_the_subject_and_stays_within_bounds() -> void:
	# Act / Assert : une porte de 11 m à 40 m remplit 42 % de l'écran à ≈ 37°
	var fov := BossFocus.zoom_fov(11.0, 40.0, 0.42, 20.0, 75.0)
	var view := 2.0 * 40.0 * tan(deg_to_rad(fov) * 0.5)
	assert_float(11.0 / view).is_equal_approx(0.42, 0.005)
	assert_float(BossFocus.zoom_fov(11.0, 400.0, 0.42, 34.0, 75.0)).is_equal(34.0)   # jamais plus serré que le plancher
	assert_float(BossFocus.zoom_fov(11.0, 2.0, 0.42, 34.0, 75.0)).is_equal(75.0)     # jamais plus large que le joueur
	assert_float(BossFocus.zoom_fov(-1.0, 40.0, 0.42, 34.0, 75.0)).is_equal(75.0)    # pas de sujet : champ normal


func test_door_sounds_are_declared() -> void:
	# Arrange
	var events: Dictionary = GameData.get_domain("audio")["events"]
	# Act / Assert
	for ev: String in ["porte_coup_1", "porte_coup_2", "porte_coup_3", "porte_grincement", "porte_arrachee", "porte_chute"]:
		assert_bool(events.has(ev)).override_failure_message(ev + " absent de audio.json").is_true()
		for f: String in (events[ev] as Dictionary)["files"]:
			assert_bool(ResourceLoader.exists("res://assets/audio/sfx/" + f)).override_failure_message(f).is_true()


func test_door_sounds_stay_loud_from_the_far_game_camera() -> void:
	# Arrange : la caméra de jeu est à ~40 m de la porte (diag 2026-12-12) : sans plancher, coups inaudibles
	const AudioService := preload("res://src/core/audio_service.gd")
	var events: Dictionary = GameData.get_domain("audio")["events"]
	# Act / Assert
	for ev: String in ["porte_coup_1", "porte_coup_2", "porte_coup_3", "porte_arrachee", "porte_chute"]:
		var at_40m := AudioService.distance_floor_db(-80.0, events[ev])
		assert_float(at_40m).override_failure_message(ev + " trop faible de loin").is_greater_equal(-6.0)
	assert_float(AudioService.distance_floor_db(-20.0, {})).is_equal(-20.0)          # sans plancher : inchangé
	assert_float(AudioService.distance_floor_db(-1.0, {"floor_db": -3.0})).is_equal(-1.0)   # jamais plus fort


func test_last_blow_carries_him_to_the_breach_before_the_walk() -> void:
	# Act / Assert : immobile jusqu'à l'arrachement, dans la brèche au début de la marche, sans recul
	assert_float(BossDoorArrival.lunge_ease(2.0, 2.9, 3.2)).is_equal(0.0)
	assert_float(BossDoorArrival.lunge_ease(2.9, 2.9, 3.2)).is_equal(0.0)
	assert_float(BossDoorArrival.lunge_ease(3.2, 2.9, 3.2)).is_equal_approx(1.0, 0.0001)
	assert_float(BossDoorArrival.lunge_ease(5.0, 2.9, 3.2)).is_equal_approx(1.0, 0.0001)
	var last := 0.0
	for i in 11:
		var v := BossDoorArrival.lunge_ease(2.9 + 0.03 * i, 2.9, 3.2)
		assert_float(v).is_greater_equal(last)
		last = v
	var a := _arrival()
	assert_float(float(a["walk_from_m"])).is_less_equal(float(a["inside_m"]))
