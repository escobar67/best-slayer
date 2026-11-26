extends GdUnitTestSuite
## Caméras de séquence (2026-11-25, GDD Feedback & juice R-F8, ADR-0017) : modèle pur des plans (orbite, raccord,
## modes d'accessibilité, secousse) et garde-fous des données de chaque héros (confort : pas de contre-plongée à la
## mort, rotations bornées).

const ShotRules := preload("res://src/gameplay/camera/shot_rules.gd")
const HEROES := ["fantassin", "severe", "breche", "demain_9"]
## Vitesse de lacet moyenne maximale entre deux clés (°/s) : au-delà, risque de nausée (contrainte 3 du cadrage).
const MAX_YAW_SPEED := 260.0


func _common() -> Dictionary:
	var f: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/feedback.json"))
	return f["sequence_camera"]


func _hero_camera(id: String) -> Dictionary:
	var h: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/heroes/%s.json" % id))
	return h["entrance"]["camera"]


func _shots(id: String) -> Dictionary:
	var shots: Dictionary = (_common()["defaults"] as Dictionary).duplicate(true)
	shots.merge(_hero_camera(id), true)
	return shots


func test_orbit_behind_right_and_front_of_a_hero_looking_down_minus_z() -> void:
	var aim := Vector3(0, 1, 0)
	assert_vector(ShotRules.orbit_position(aim, 0.0, 0.0, 0.0, 4.0)).is_equal_approx(Vector3(0, 1, 4), Vector3.ONE * 0.001)
	assert_vector(ShotRules.orbit_position(aim, 0.0, 90.0, 0.0, 4.0)).is_equal_approx(Vector3(4, 1, 0), Vector3.ONE * 0.001)
	assert_vector(ShotRules.orbit_position(aim, 0.0, 180.0, 0.0, 4.0)).is_equal_approx(Vector3(0, 1, -4), Vector3.ONE * 0.001)
	# Élévation : au-dessus de la cible
	assert_float(ShotRules.orbit_position(aim, 0.0, 0.0, 30.0, 4.0).y).is_equal_approx(3.0, 0.001)
	# Repère tourné : derrière un héros qui regarde +X (rotation.y = -90°)
	assert_vector(ShotRules.orbit_position(aim, -PI / 2.0, 0.0, 0.0, 4.0)).is_equal_approx(Vector3(-4, 1, 0), Vector3.ONE * 0.001)


func test_look_basis_faces_the_aim_and_keeps_the_horizon_without_roll() -> void:
	var b := ShotRules.look_basis(Vector3(0, 2, 4), Vector3(0, 1, 0))
	assert_vector(-b.z).is_equal_approx((Vector3(0, 1, 0) - Vector3(0, 2, 4)).normalized(), Vector3.ONE * 0.001)
	assert_float(b.x.y).is_equal_approx(0.0, 0.0001)
	var rolled := ShotRules.look_basis(Vector3(0, 2, 4), Vector3(0, 1, 0), 10.0)
	assert_float(absf(rolled.x.y)).is_greater(0.1)


func test_handoff_waits_then_ends_exactly_when_the_remaining_time_reaches_zero() -> void:
	# Plus de temps que le raccord : rien ne bouge
	assert_float(ShotRules.advance_blend(0.0, 0.1, 1.0, 0.5)).is_equal(0.0)
	var s := 0.0
	var remaining := 0.5
	var steps := 0
	# Seuil 0,0001 et pas 0 : 0,5 − 30 × (1/60) en flottants laisse un reste de l'ordre de 1e-17 (31e pas fantôme)
	while remaining > 0.0001:
		s = ShotRules.advance_blend(s, 1.0 / 60.0, remaining, 0.5)
		remaining -= 1.0 / 60.0
		steps += 1
		if remaining > 0.0001:
			assert_float(s).is_less(1.0)
	assert_float(ShotRules.advance_blend(s, 1.0 / 60.0, 0.0, 0.5)).is_equal(1.0)
	assert_int(steps).is_equal(30)


func test_skip_shortens_the_handoff_without_jumping() -> void:
	var s := ShotRules.advance_blend(0.0, 1.0 / 60.0, 1.0, 0.6)   # avant le raccord
	assert_float(s).is_equal(0.0)
	# Arrivée passée : il reste 0,3 s, le raccord part de 0 et avance d'un pas régulier
	var s1 := ShotRules.advance_blend(s, 1.0 / 60.0, 0.3, 0.6)
	assert_float(s1).is_equal_approx(1.0 / 18.0, 0.0001)
	assert_float(ShotRules.blend_weight(s1)).is_less(0.02)


func test_off_mode_has_no_shot_and_reduced_mode_has_no_orbit_roll_or_shake() -> void:
	var common := _common()
	var cam := _shots("fantassin")
	assert_dict(ShotRules.resolve(common, cam, "arrival", "off", false)).is_empty()
	var red := ShotRules.resolve(common, cam, "arrival", "reduced", false)
	assert_array(red["shake"]).is_empty()
	assert_str(str(red["frame"])).is_equal("camera")
	var game := ShotRules.game_pose({"distance": 3.9, "pitch_deg": -10.0, "pivot_height": 1.6, "shoulder_offset": 1.1}, 80.0)
	for t in [0.0, 0.3, 0.6, 1.0, 1.5]:
		var v := ShotRules.sample(red, t, game)
		assert_float(float(v["yaw"])).is_equal(0.0)
		assert_float(float(v["roll"])).is_equal(0.0)
		# Mouvement court : au plus `amount` de l'écart avec la pose de jeu
		assert_float(absf(float(v["elev"]) - 10.0)).is_less_equal(absf(-34.0 - 10.0) * float(common["reduced"]["amount"]) + 0.01)


func test_coop_variant_replaces_the_death_shot_with_a_shorter_one() -> void:
	var common := _common()
	var solo := ShotRules.resolve(common, _shots("severe"), "death", "full", false)
	var coop := ShotRules.resolve(common, _shots("severe"), "death", "full", true)
	assert_float(ShotRules.last_key_time(coop)).is_less(ShotRules.last_key_time(solo))
	assert_bool(coop.has("coop")).is_false()


## Retour de capture du 2026-11-26 (`camera-demain_9-mort-coop-planche`) : l'allié placé entre la caméra et le corps
## remplissait le premier plan et cachait la chute. Le plan de mort coop tourne pour que l'allié reste DERRIÈRE le
## corps ou sur le côté, jamais devant l'objectif.
func test_coop_death_turns_away_from_an_ally_standing_between_camera_and_body() -> void:
	var clear := float(_common()["coop"]["ally_clear_deg"])
	assert_float(clear).is_between(90.0, 170.0)
	# Arrange : caméra derrière (+Z), allié derrière à droite (+X, +Z) : il est dans l'axe de l'objectif
	var cam_dir := Vector3(0, 0, 1)
	var ally_dir := Vector3(4.0, 0, 2.5)
	# Act
	var turn := ShotRules.ally_clear_yaw(cam_dir, ally_dir, clear, 0.0)
	# Assert : la caméra s'écarte de l'allié (vers −X, lacet négatif) jusqu'à `clear` degrés de lui
	assert_float(turn).is_less(0.0)
	var a := deg_to_rad(turn)
	var turned := Vector3(sin(a), 0, cos(a))
	var angle := rad_to_deg(turned.angle_to(Vector3(ally_dir.x, 0, ally_dir.z).normalized()))
	assert_float(angle).is_equal_approx(clear, 0.01)
	# Allié déjà de l'autre côté du corps (devant le héros) : aucun changement
	assert_float(ShotRules.ally_clear_yaw(cam_dir, Vector3(0.5, 0, -4.0), clear, 0.0)).is_equal(0.0)
	# Allié pile dans l'axe : le côté déjà pris (`prefer`) est gardé, pas de bascule d'une image à l'autre
	assert_float(ShotRules.ally_clear_yaw(cam_dir, Vector3(0, 0, 3.0), clear, 1.0)).is_greater(0.0)
	assert_float(ShotRules.ally_clear_yaw(cam_dir, Vector3(0, 0, 3.0), clear, -1.0)).is_less(0.0)
	# Allié sur le corps (distance nulle) : rien à faire
	assert_float(ShotRules.ally_clear_yaw(cam_dir, Vector3.ZERO, clear, 0.0)).is_equal(0.0)


func test_death_hold_drifts_slowly_after_the_last_key() -> void:
	var shot := ShotRules.resolve(_common(), _shots("fantassin"), "death", "full", false)
	var last := ShotRules.last_key_time(shot)
	var a := ShotRules.sample(shot, last)
	var b := ShotRules.sample(shot, last + 2.0)
	assert_float(float(b["yaw"]) - float(a["yaw"])).is_equal_approx(2.0 * float(shot["drift_deg_s"]), 0.001)
	assert_float(float(b["elev"])).is_equal(float(a["elev"]))


func test_shake_is_deterministic_decays_and_respects_the_shake_option() -> void:
	var ev := [{"t": 0.5, "amount": 1.0, "decay_s": 0.1}]
	assert_vector(ShotRules.shake_offset(ev, 0.4, 1.0)).is_equal(Vector2.ZERO)
	var a := ShotRules.shake_offset(ev, 0.52, 1.0)
	assert_vector(ShotRules.shake_offset(ev, 0.52, 1.0)).is_equal(a)
	assert_float(ShotRules.shake_offset(ev, 1.5, 1.0).length()).is_equal(0.0)
	assert_vector(ShotRules.shake_offset(ev, 0.52, 0.0)).is_equal(Vector2.ZERO)
	assert_float(ShotRules.shake_offset(ev, 0.52, 0.5).length()).is_equal_approx(a.length() * 0.5, 0.0001)


func test_blend_transform_ends_on_each_pose() -> void:
	var a := Transform3D(Basis(), Vector3(1, 2, 3))
	var b := Transform3D(Basis(Vector3.UP, 1.0), Vector3(4, 5, 6))
	assert_bool(ShotRules.blend_transform(a, b, 0.0).is_equal_approx(a)).is_true()
	assert_bool(ShotRules.blend_transform(a, b, 1.0).is_equal_approx(b)).is_true()


func test_every_hero_has_an_arrival_shot_that_covers_its_lock() -> void:
	for id: String in HEROES:
		var h: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/heroes/%s.json" % id))
		var shot := ShotRules.resolve(_common(), _shots(id), "arrival", "full", false)
		assert_dict(shot).override_failure_message("%s : pas de plan d'arrivée" % id).is_not_empty()
		var lock := float(h["entrance"]["arrival"]["lock_s"])
		assert_float(ShotRules.last_key_time(shot)).override_failure_message("%s : plan plus court que le verrou" % id) \
			.is_greater_equal(lock - 0.01)
		assert_float(float(shot["return_s"])).is_less(lock)


func test_comfort_no_low_angle_on_death_and_bounded_yaw_speed() -> void:
	for id: String in HEROES:
		for phase: String in ["arrival", "death", "respawn", "revive"]:
			for coop: bool in [false, true]:
				var shot := ShotRules.resolve(_common(), _shots(id), phase, "full", coop)
				if shot.is_empty():
					continue
				var prev: Dictionary = {}
				for key: Dictionary in shot["keys"]:
					if phase == "death":
						assert_float(float(key.get("elev", 10.0))).override_failure_message("%s : contre-plongée à la mort" % id) \
							.is_greater_equal(0.0)
					assert_float(absf(float(key.get("roll", 0.0)))).is_less_equal(4.0)
					if key.has("yaw"):
						if not prev.is_empty():
							var dt := float(key["t"]) - float(prev["t"])
							var speed := absf(float(key["yaw"]) - float(prev["yaw"])) / maxf(dt, 0.001)
							assert_float(speed).override_failure_message("%s %s : lacet %.0f °/s" % [id, phase, speed]) \
								.is_less_equal(MAX_YAW_SPEED)
						prev = key
