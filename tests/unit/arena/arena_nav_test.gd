extends GdUnitTestSuite
## Navigation sur le plan d'arène : contournement d'un obstacle, ligne droite quand la voie est libre.

const ArenaLayout := preload("res://src/gameplay/arena/arena_layout.gd")
const ArenaNav := preload("res://src/gameplay/arena/arena_nav.gd")

const SPEED := 4.0


func _layout_with_wall() -> ArenaLayout:
	var layout := ArenaLayout.new()
	layout.setup(30, 2.0)
	# muret de 5 cases en travers de l'axe X, entre l'ennemi (à l'ouest) et la cible (à l'est)
	for j in range(13, 18):
		layout.put(15, j, ArenaLayout.OBSTACLE)
	return layout


func test_free_path_keeps_the_desired_velocity() -> void:
	var nav := ArenaNav.new(_layout_with_wall())
	var desired := Vector3(0, 0, SPEED)
	assert_vector(nav.steer(Vector3(-10, 0, -20), desired, Vector3(-10, 0, 20))).is_equal(desired)


func test_blocked_path_goes_around_at_the_same_speed() -> void:
	var nav := ArenaNav.new(_layout_with_wall())
	var from := Vector3(-0.5, 0, 1.0)
	var out := nav.steer(from, Vector3(SPEED, 0, 0), Vector3(12, 0, 1.0))
	assert_float(Vector2(out.x, out.z).length()).is_equal_approx(SPEED, 0.01)
	assert_float(absf(out.z)).is_greater(0.5)


func test_walking_the_field_reaches_the_target_cell() -> void:
	var nav := ArenaNav.new(_layout_with_wall())
	var cell := Vector2i(10, 15)
	var target := Vector2i(20, 15)
	for step in 60:
		if cell == target:
			break
		cell = nav.next_cell(cell, target)
		assert_bool(nav.blocked(cell.x, cell.y)).is_false()
	assert_vector(cell).is_equal(target)


func test_retreating_enemy_is_left_to_physics() -> void:
	var nav := ArenaNav.new(_layout_with_wall())
	var away := Vector3(SPEED, 0, 0)
	assert_vector(nav.steer(Vector3(-0.5, 0, 1.0), away, Vector3(-12, 0, 1.0))).is_equal(away)


func test_target_on_an_obstacle_aims_at_the_nearest_floor() -> void:
	var nav := ArenaNav.new(_layout_with_wall())
	assert_vector(nav.next_cell(Vector2i(10, 15), Vector2i(15, 15))).is_not_equal(Vector2i(-1, -1))
