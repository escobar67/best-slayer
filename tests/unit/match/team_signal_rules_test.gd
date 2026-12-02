extends GdUnitTestSuite
## Signal de coop (idée retenue par Juan David le 2026-12-02) : choix de la cible visée, cadence par joueur, filtrage
## d'une demande d'invité chez l'hôte, point du sol visé sans décor. `src/gameplay/match/team_signal_rules.gd`.

const Rules := preload("res://src/gameplay/match/team_signal_rules.gd")
const GameData := preload("res://src/core/game_data.gd")

const CENTER := Vector2(640, 360)
const GROUND := Vector3(1, 0, -12)


func _cfg() -> Dictionary:
	return (GameData.get_domain("hud").get("team_signal", {}) as Dictionary).duplicate(true)


func test_enemy_near_the_center_is_marked_before_a_closer_object() -> void:
	# Arrange : un objet pile au centre, un ennemi à 30 px
	var c := [{"kind": "object", "screen": CENTER, "dist": 5.0}, {"kind": "enemy", "screen": CENTER + Vector2(30, 0), "dist": 20.0}]
	# Act
	var got := Rules.pick(CENTER, 1.0, c, GROUND, _cfg())
	# Assert
	assert_str(str(got["kind"])).is_equal("enemy")
	assert_int(int(got["index"])).is_equal(1)


func test_object_is_marked_when_no_enemy_is_under_the_center() -> void:
	var c := [{"kind": "enemy", "screen": CENTER + Vector2(300, 0), "dist": 10.0}, {"kind": "object", "screen": CENTER + Vector2(0, 20), "dist": 9.0}]
	var got := Rules.pick(CENTER, 1.0, c, GROUND, _cfg())
	assert_str(str(got["kind"])).is_equal("object")
	assert_int(int(got["index"])).is_equal(1)


func test_nothing_under_the_center_rallies_on_the_ground_point() -> void:
	var c := [{"kind": "enemy", "screen": CENTER + Vector2(0, 200), "dist": 10.0}]
	var got := Rules.pick(CENTER, 1.0, c, GROUND, _cfg())
	assert_str(str(got["kind"])).is_equal("rally")
	assert_int(int(got["index"])).is_equal(-1)
	assert_vector(got["pos"]).is_equal(GROUND)


func test_enemy_beyond_max_range_is_ignored() -> void:
	var cfg := _cfg()
	var c := [{"kind": "enemy", "screen": CENTER, "dist": float(cfg["max_range_m"]) + 1.0}]
	assert_str(str(Rules.pick(CENTER, 1.0, c, GROUND, cfg)["kind"])).is_equal("rally")


func test_pick_radius_scales_with_the_screen_height() -> void:
	# Arrange : 100 px d'écart, hors du rayon à 720p (70 px), dedans à 1440p (k = 2 → 140 px)
	var cfg := _cfg()
	var c := [{"kind": "enemy", "screen": CENTER + Vector2(100, 0), "dist": 10.0}]
	assert_str(str(Rules.pick(CENTER, 1.0, c, GROUND, cfg)["kind"])).is_equal("rally")
	assert_str(str(Rules.pick(CENTER, 2.0, c, GROUND, cfg)["kind"])).is_equal("enemy")


func test_two_enemies_at_the_same_offset_the_nearest_in_metres_wins() -> void:
	var c := [{"kind": "enemy", "screen": CENTER + Vector2(10, 0), "dist": 30.0}, {"kind": "enemy", "screen": CENTER + Vector2(-11, 0), "dist": 8.0}]
	assert_int(int(Rules.pick(CENTER, 1.0, c, GROUND, _cfg())["index"])).is_equal(1)


func test_a_player_cannot_signal_twice_within_the_cooldown() -> void:
	# Arrange
	var cfg := _cfg()
	var gap := int(float(cfg["cooldown_s"]) * 1000.0)
	var last := {}
	# Act / Assert : premier accepté, second trop tôt refusé, un autre joueur libre, puis de nouveau accepté
	assert_bool(Rules.allow(last, 2, 1000, cfg)).is_true()
	assert_bool(Rules.allow(last, 2, 1000 + gap - 1, cfg)).is_false()
	assert_bool(Rules.allow(last, 3, 1000 + gap - 1, cfg)).is_true()
	assert_bool(Rules.allow(last, 2, 1000 + gap, cfg)).is_true()


func test_host_refuses_malformed_or_out_of_bounds_requests() -> void:
	assert_dict(Rules.sanitize({"kind": "enemy", "pos": Vector3(1, 0, 2), "ref": 17}, 300.0)).is_equal(
		{"kind": "enemy", "pos": Vector3(1, 0, 2), "ref": 17})
	assert_dict(Rules.sanitize({"kind": "dance", "pos": Vector3.ZERO, "ref": 0}, 300.0)).is_empty()
	assert_dict(Rules.sanitize({"kind": "rally", "pos": Vector3(400, 0, 0), "ref": 0}, 300.0)).is_empty()
	assert_dict(Rules.sanitize({"kind": "rally", "pos": Vector3(NAN, 0, 0), "ref": 0}, 300.0)).is_empty()
	assert_dict(Rules.sanitize({"kind": "rally", "pos": "ici", "ref": 0}, 300.0)).is_empty()
	assert_dict(Rules.sanitize({"kind": "object", "pos": Vector3.ZERO}, 300.0)).is_empty()


func test_a_rally_never_carries_a_target_reference() -> void:
	assert_int(int(Rules.sanitize({"kind": "rally", "pos": Vector3.ZERO, "ref": 42}, 300.0)["ref"])).is_equal(0)


func test_ground_point_without_scenery_is_on_the_feet_plane_and_capped() -> void:
	# Arrange : caméra à 3 m de haut, regard plongeant à 45° vers -Z ; puis regard à l'horizontale
	var down := Rules.ground_on_plane(Vector3(0, 3, 0), Vector3(0, -1, -1), 0.0, 45.0)
	var level := Rules.ground_on_plane(Vector3(0, 3, 0), Vector3(0, 0, -1), 0.0, 45.0)
	# Assert
	assert_vector(down).is_equal_approx(Vector3(0, 0, -3), Vector3(0.001, 0.001, 0.001))
	assert_vector(level).is_equal_approx(Vector3(0, 0, -45), Vector3(0.001, 0.001, 0.001))


func test_signal_action_exists_with_mouse_and_pad_bindings() -> void:
	var info := preload("res://src/core/settings_model.gd").action_info("team_signal")
	assert_dict(info.get("kb", {})).is_equal({"t": "mouse", "c": MOUSE_BUTTON_MIDDLE})
	assert_dict(info.get("pad", {})).is_equal({"t": "pad", "c": JOY_BUTTON_DPAD_DOWN})
