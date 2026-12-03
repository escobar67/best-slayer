extends GdUnitTestSuite
## Visée au viseur fixe (décision de Juan David du 2026-12-02 : tout part vers le viseur, en hauteur aussi, mêlée
## comprise) : `aim_rules.gd` (point visé → lacet et tangage, arrivée au ras du sol) et secteur de mêlée incliné
## (`HitQuery.wedge_transform`).

const AimRules := preload("res://src/gameplay/player/aim_rules.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const EPS := Vector3(0.0001, 0.0001, 0.0001)


func test_point_straight_ahead_gives_zero_yaw_and_pitch() -> void:
	var aim := AimRules.aim_from(Vector3(0, 1.2, 0), Vector3(0, 1.2, -10), Vector3.FORWARD, 2.0)
	assert_vector(aim).is_equal_approx(Vector2.ZERO, Vector2(0.0001, 0.0001))


func test_point_above_and_to_the_right_aims_up_and_right() -> void:
	# Arrange : 10 m devant, 10 m à droite, 10 m plus haut que la poitrine
	var aim := AimRules.aim_from(Vector3(0, 1.2, 0), Vector3(10, 11.2, -10), Vector3.FORWARD, 2.0)
	# Assert : à droite = lacet négatif (convention du jeu), tangage atan(10 / 14,1) ≈ 35,3°
	assert_float(aim.x).is_equal_approx(-PI / 4.0, 0.0001)
	assert_float(rad_to_deg(aim.y)).is_equal_approx(35.26, 0.01)


func test_aim_vector_is_the_inverse_of_aim_from() -> void:
	var dir := AimRules.vector(0.7, -0.3)
	var aim := AimRules.aim_from(Vector3.ZERO, dir * 20.0, Vector3.FORWARD, 2.0)
	assert_vector(aim).is_equal_approx(Vector2(0.7, -0.3), Vector2(0.0001, 0.0001))


func test_point_too_close_falls_back_to_the_camera_axis() -> void:
	# Arrange : le rayon touche un mur collé au héros ; la caméra regarde un peu vers le haut
	var cam_dir := AimRules.vector(0.0, 0.2)
	var aim := AimRules.aim_from(Vector3(0, 1.2, 0), Vector3(0.5, 0.0, -0.5), cam_dir, 2.0)
	assert_vector(aim).is_equal_approx(Vector2(0.0, 0.2), Vector2(0.0001, 0.0001))


func test_shot_aimed_at_the_floor_stops_just_above_it() -> void:
	# Arrange : tir depuis 1,05 m, vers le bas à 45°, portée 8 m
	var p := AimRules.clamp_above_floor(Vector3(0, 1.05, 0), AimRules.vector(0.0, -PI / 4.0), 8.0, 0.0, 0.35)
	# Assert : arrêté à 0,35 m du sol, 0,7 m devant
	assert_vector(p).is_equal_approx(Vector3(0, 0.35, -0.7), EPS)


func test_level_or_rising_shot_keeps_its_full_reach() -> void:
	var level := AimRules.clamp_above_floor(Vector3(0, 1.05, 0), Vector3.FORWARD, 8.0, 0.0, 0.35)
	var rising := AimRules.clamp_above_floor(Vector3(0, 1.05, 0), AimRules.vector(0.0, 0.5), 8.0, 0.0, 0.35)
	assert_vector(level).is_equal_approx(Vector3(0, 1.05, -8), EPS)
	assert_float(rising.distance_to(Vector3(0, 1.05, 0))).is_equal_approx(8.0, 0.0001)


func test_level_melee_wedge_is_exactly_the_old_one() -> void:
	var origin := Vector3(3, 0, 4)
	var xf := HitQuery.wedge_transform(origin, Vector3.RIGHT, -0.4, 0.0, 1.2)
	assert_vector(xf.origin).is_equal_approx(origin + Vector3(0, -0.4, 0), EPS)
	assert_vector(-xf.basis.z).is_equal_approx(Vector3.RIGHT, EPS)


func test_melee_wedge_tilts_up_around_the_chest() -> void:
	# Arrange
	var origin := Vector3(0, 0, 0)
	var pitch := deg_to_rad(40.0)
	# Act
	var xf := HitQuery.wedge_transform(origin, Vector3.FORWARD, -0.4, pitch, 1.2)
	# Assert : l'axe du secteur monte de 40°, et la poitrine ne bouge pas (point fixe de la rotation)
	assert_vector(-xf.basis.z).is_equal_approx(AimRules.vector(0.0, pitch), EPS)
	var chest_local := Vector3(0, 1.6, 0)   # poitrine dans le repère d'origine du secteur (1,2 + 0,4)
	assert_vector(xf * chest_local).is_equal_approx(Vector3(0, 1.2, 0), EPS)


# --- Morceau 2 (2026-12-03) : zones posées au sol sous le viseur ---

func test_ground_distance_hits_the_floor_where_the_aim_points() -> void:
	# Arrange : poitrine à 1,2 m, viseur baissé vers un point du sol à 3 m
	var pitch := -atan2(1.2, 3.0)
	# Act / Assert : la zone tombe à 3 m, sous le viseur
	assert_float(AimRules.ground_distance(pitch, 1.2, 1.5, 6.0)).is_equal_approx(3.0, 0.0001)


func test_ground_distance_never_exceeds_the_skill_range() -> void:
	# Viseur à peine baissé (le sol est touché à 20 m) : la zone reste à la portée de la compétence
	assert_float(AimRules.ground_distance(-atan2(1.2, 20.0), 1.2, 1.5, 4.7)).is_equal(4.7)


func test_ground_distance_keeps_a_minimum_when_aiming_at_the_feet() -> void:
	assert_float(AimRules.ground_distance(-PI / 2.0 + 0.01, 1.2, 1.5, 4.7)).is_equal(1.5)


func test_ground_distance_is_the_range_when_aiming_level_or_up() -> void:
	# Sans visée (bot, rejeu : tangage 0) ou vers le ciel : portée pleine, comme avant le viseur
	assert_float(AimRules.ground_distance(0.0, 1.2, 1.5, 4.7)).is_equal(4.7)
	assert_float(AimRules.ground_distance(0.4, 1.2, 1.5, 4.7)).is_equal(4.7)
	assert_float(AimRules.ground_distance(NAN, 1.2, 1.5, 4.7)).is_equal(4.7)
