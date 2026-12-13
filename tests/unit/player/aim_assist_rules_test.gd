extends GdUnitTestSuite
## Aide à la visée à la manette (viseur fixe, morceau 2 du 2026-12-03) : `aim_assist_rules.gd`.

const Rules := preload("res://src/gameplay/player/aim_assist_rules.gd")


func test_pick_takes_the_enemy_closest_to_the_centre_inside_the_cone() -> void:
	# Arrange : caméra vers −Z ; un ennemi à 4° à droite, un à 2° à gauche, un à 20° (hors cône)
	var points := [
		Vector3(sin(deg_to_rad(4.0)), 0.0, -cos(deg_to_rad(4.0))) * 10.0,
		Vector3(-sin(deg_to_rad(2.0)), 0.0, -cos(deg_to_rad(2.0))) * 10.0,
		Vector3(sin(deg_to_rad(20.0)), 0.0, -cos(deg_to_rad(20.0))) * 10.0,
	]
	assert_int(Rules.pick(Vector3.ZERO, Vector3.FORWARD, points, 6.0, 30.0)).is_equal(1)


func test_pick_ignores_enemies_outside_the_cone_or_too_far() -> void:
	var far := [Vector3(0, 0, -40)]
	var wide := [Vector3(sin(deg_to_rad(10.0)), 0.0, -cos(deg_to_rad(10.0))) * 10.0]
	assert_int(Rules.pick(Vector3.ZERO, Vector3.FORWARD, far, 6.0, 30.0)).is_equal(-1)
	assert_int(Rules.pick(Vector3.ZERO, Vector3.FORWARD, wide, 6.0, 30.0)).is_equal(-1)


func test_slowdown_is_strongest_at_the_centre_and_fades_at_the_edge() -> void:
	assert_float(Rules.slowdown(0.0, 6.0, 0.55)).is_equal_approx(0.55, 0.0001)
	assert_float(Rules.slowdown(3.0, 6.0, 0.55)).is_equal_approx(0.775, 0.0001)
	assert_float(Rules.slowdown(6.0, 6.0, 0.55)).is_equal(1.0)


func test_pull_is_proportional_to_the_stick_and_capped_by_its_speed() -> void:
	# 14°/s, stick à fond, 1/60 s : 0,233° vers une cible à 3° à gauche
	var pull := Rules.pull(Vector2(deg_to_rad(3.0), 0.0), 1.0, 14.0, 1.0 / 60.0)
	assert_float(rad_to_deg(pull.x)).is_equal_approx(14.0 / 60.0, 0.0001)
	var half := Rules.pull(Vector2(deg_to_rad(3.0), 0.0), 0.5, 14.0, 1.0 / 60.0)
	assert_float(half.x).is_equal_approx(pull.x * 0.5, 0.000001)


func test_pull_never_overshoots_the_target_and_needs_the_stick() -> void:
	var err := Vector2(deg_to_rad(0.05), deg_to_rad(-0.05))
	assert_vector(Rules.pull(err, 1.0, 14.0, 1.0 / 60.0)).is_equal_approx(err, Vector2(0.000001, 0.000001))
	assert_vector(Rules.pull(Vector2(0.05, 0.0), 0.0, 14.0, 1.0 / 60.0)).is_equal(Vector2.ZERO)


func test_error_to_points_left_and_up_toward_a_target_above_on_the_left() -> void:
	var err := Rules.error_to(Vector3.ZERO, Vector3.FORWARD, Vector3(-1.0, 1.0, -10.0))
	assert_float(err.x).is_greater(0.0)   # à gauche = lacet positif (convention du jeu)
	assert_float(err.y).is_greater(0.0)   # en haut = tangage positif


func test_melee_snap_pulls_the_strike_to_a_close_enemy() -> void:
	# Ennemi à 2 m devant, 6° à côté de la visée : la frappe se tourne vers lui
	var yaw_off := deg_to_rad(6.0)
	var enemy := Vector3(-sin(yaw_off), 0.0, -cos(yaw_off)) * 2.0
	var out: float = preload("res://src/gameplay/player/aim_assist_rules.gd").melee_snap_yaw(Vector3.ZERO, 0.0, [enemy], 10.0, 4.5)
	assert_float(out).is_equal_approx(yaw_off, 0.001)


func test_melee_snap_ignores_far_or_wide_enemies() -> void:
	var rules := preload("res://src/gameplay/player/aim_assist_rules.gd")
	var wide := Vector3(-sin(deg_to_rad(25.0)), 0.0, -cos(deg_to_rad(25.0))) * 2.0
	assert_float(rules.melee_snap_yaw(Vector3.ZERO, 0.0, [wide], 10.0, 4.5)).is_equal(0.0)
	assert_float(rules.melee_snap_yaw(Vector3.ZERO, 0.0, [Vector3(0, 0, -9.0)], 10.0, 4.5)).is_equal(0.0)
