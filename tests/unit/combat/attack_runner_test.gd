extends GdUnitTestSuite
## GDD Combat F3 / CA-04 et F4 / CA-05 (partie logique).

const R := preload("res://src/gameplay/combat/attack_runner.gd")


func _run(r: RefCounted) -> Array:
	var events: Array = []
	for i in 40:
		var e: String = r.step()
		events.append(e)
		if e == "done":
			break
	return events


func test_combo_hit_is_3_3_8_ticks() -> void:
	var r := R.new()
	r.start(R.scaled_phases(R.DEFAULT_PHASES, 1.0))
	var ev := _run(r)
	assert_int(ev.size()).is_equal(14)
	assert_int(ev.count("active")).is_equal(3)
	assert_array(ev.slice(0, 3)).is_equal(["", "", ""])
	assert_str(ev[13]).is_equal("done")


func test_finisher_is_22_4_14_ticks() -> void:
	var r := R.new()
	r.start(R.scaled_phases(R.DEFAULT_FINISHER_PHASES, 1.0))
	var ev := _run(r)
	assert_int(ev.size()).is_equal(40)
	assert_int(ev.count("active")).is_equal(4)


func test_attack_speed_scales_with_floor() -> void:
	assert_array(R.scaled_phases([3, 3, 8], 2.0)).is_equal([2, 2, 4])
	assert_array(R.scaled_phases([3, 3, 8], 10.0)).is_equal([1, 1, 1])
	assert_array(R.scaled_phases([3, 3, 8], 0.1)).is_equal([10, 10, 27])  # plancher 0,3


func test_combo_window_opens_at_recovery() -> void:
	var r := R.new()
	r.start([3, 3, 8])
	for i in 6:
		r.step()
	assert_int(r.combo_window_left).is_equal(R.DEFAULT_COMBO_WINDOW)


func test_sectors_cover_arc_without_gap() -> void:
	var n := 3
	var prev_end := -70.0
	for k in range(1, n + 1):
		var s := R.sector(k, n, 70.0)
		assert_float(s.x).is_equal_approx(prev_end, 0.001)
		prev_end = s.y
	assert_float(prev_end).is_equal_approx(70.0, 0.001)
	# coup 2 : sens inverse
	assert_vector(R.sector(1, n, 70.0, true)).is_equal_approx(Vector2(23.333, 70.0), Vector2(0.01, 0.01))


func test_cancel_keeps_combo() -> void:
	var r := R.new()
	r.start([3, 3, 8])
	r.step()
	r.cancel(true)
	assert_bool(r.is_busy()).is_false()
	assert_int(r.combo_window_left).is_equal(R.DEFAULT_COMBO_WINDOW)
