extends GdUnitTestSuite
## Renforts des boss (avis extérieur du 2026-12-05, priorité 2) : `SpawnPlacer.keep_away` écarte un point à au moins
## `boss_add_min_distance` m de tout héros, sans hasard, et le garde dans l'arène (carrée ou ronde).

const SpawnPlacer := preload("res://src/gameplay/waves/spawn_placer.gd")
const GameData := preload("res://src/core/game_data.gd")

const SQUARE := {"arena_half_size": 27.0}
const DISC := {"arena_radius": 28.5}


func test_point_too_close_is_pushed_along_the_hero_axis() -> void:
	var p := SpawnPlacer.keep_away(Vector3(1.0, 0.0, 0.0), [Vector3.ZERO], 4.0, SQUARE)
	assert_float(SpawnPlacer.flat_distance(p, Vector3.ZERO)).is_greater_equal(4.0)
	assert_float(p.z).is_equal_approx(0.0, 0.001)
	assert_float(p.x).is_greater(0.0)


func test_point_far_enough_is_unchanged() -> void:
	var q := Vector3(6.0, 0.0, -2.0)
	assert_vector(SpawnPlacer.keep_away(q, [Vector3.ZERO], 4.0, SQUARE)).is_equal(q)


func test_point_on_the_hero_goes_away_from_the_center() -> void:
	var hero := Vector3(10.0, 0.0, 0.0)
	var p := SpawnPlacer.keep_away(hero, [hero], 4.0, SQUARE)
	assert_float(SpawnPlacer.flat_distance(p, hero)).is_greater_equal(4.0)
	assert_bool(SpawnPlacer.in_arena(p, SQUARE)).is_true()


func test_hero_against_the_wall_turns_around_him_and_stays_inside() -> void:
	for cfg: Dictionary in [SQUARE, DISC]:
		var edge := 27.0 if cfg.has("arena_half_size") else 28.5
		var hero := Vector3(edge - 0.5, 0.0, 0.0)
		var p := SpawnPlacer.keep_away(Vector3(edge, 0.0, 0.0), [hero], 4.0, cfg)
		assert_bool(SpawnPlacer.in_arena(p, cfg)).override_failure_message(str(cfg)).is_true()
		assert_float(SpawnPlacer.flat_distance(p, hero)).override_failure_message(str(cfg)).is_greater_equal(4.0)


func test_every_hero_is_kept_away_in_coop() -> void:
	var heroes := [Vector3(0.0, 0.0, 0.0), Vector3(5.0, 0.0, 0.0)]
	var p := SpawnPlacer.keep_away(Vector3(2.5, 0.0, 0.0), heroes, 4.0, SQUARE)
	assert_float(SpawnPlacer.nearest(p, heroes)).is_greater_equal(4.0)


func test_same_input_same_point() -> void:
	var a := SpawnPlacer.keep_away(Vector3(0.5, 0.0, 0.3), [Vector3.ZERO], 4.0, SQUARE)
	var b := SpawnPlacer.keep_away(Vector3(0.5, 0.0, 0.3), [Vector3.ZERO], 4.0, SQUARE)
	assert_vector(a).is_equal(b)


func test_boss_adds_keep_four_metres_in_the_data() -> void:
	assert_float(float(GameData.get_domain("arena_waves")["boss_add_min_distance"])).is_equal(4.0)
