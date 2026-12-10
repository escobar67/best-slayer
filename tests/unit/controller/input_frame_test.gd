extends GdUnitTestSuite

const F := preload("res://src/gameplay/player/input_frame.gd")


func test_roundtrip_and_flags() -> void:
	var f := F.make(42, Vector2(0.6, -0.8), 1.25, F.JUMP | F.ATTACK)
	var g := F.from_dict(f.to_dict())
	assert_int(g.tick).is_equal(42)
	assert_vector(g.move).is_equal_approx(Vector2(0.6, -0.8), Vector2(0.0001, 0.0001))
	assert_float(g.yaw).is_equal_approx(1.25, 0.0001)
	assert_bool(g.has(F.JUMP)).is_true()
	assert_bool(g.has(F.ATTACK)).is_true()
	assert_bool(g.has(F.DASH)).is_false()


func test_move_is_clamped() -> void:
	assert_float(F.make(0, Vector2(3, 4), 0.0, 0).move.length()).is_equal_approx(1.0, 0.0001)


func test_simulation_never_reads_input_singleton() -> void:
	# CA-08 : seul LocalInput lit `Input` côté héros
	for path in ["res://src/gameplay/player/player.gd", "res://src/gameplay/player/hero_movement.gd",
			"res://src/gameplay/player/hero_skill.gd", "res://src/gameplay/player/hero_ultimate.gd",
			"res://src/gameplay/player/hero_sheet.gd", "res://src/gameplay/player/hero_attack.gd",
			"res://src/gameplay/player/hero_plunge.gd", "res://src/gameplay/player/hero_rush.gd",
			"res://src/gameplay/player/hero_setup.gd", "res://src/gameplay/player/hero_progress.gd",
			"res://src/gameplay/player/hero_life.gd", "res://src/gameplay/player/hero_tick.gd"]:
		var src := FileAccess.get_file_as_string(path)
		var regex := RegEx.create_from_string("\\bInput\\.(?!mouse_mode)")
		assert_object(regex.search(src)).override_failure_message("%s lit Input directement" % path).is_null()
		assert_bool(src.contains("Input.mouse_mode")).override_failure_message("%s touche la souris" % path).is_false()
