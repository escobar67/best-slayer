extends GdUnitTestSuite
## Historique de positions de la compensation de latence : borné à rewind_max_ms, relecture au tick visé.

const PositionHistory := preload("res://src/net/position_history.gd")


func _filled() -> RefCounted:
	var h := PositionHistory.new(250.0, 60)
	for t in range(100, 130):
		h.record(t, {1: Vector3(float(t), 0.0, 0.0)})
	return h


func test_returns_the_position_of_the_requested_tick() -> void:
	var h := _filled()
	assert_float(h.position_of(1, 120, 129).x).is_equal(120.0)


func test_rewind_is_capped_at_the_maximum() -> void:
	# 250 ms à 60 Hz = 15 ticks : demander 25 ticks en arrière donne le plus vieux tick permis
	var h := _filled()
	assert_int(h.oldest_allowed(129)).is_equal(114)
	assert_float(h.position_of(1, 104, 129).x).is_equal(114.0)


func test_future_ticks_are_clamped_to_now() -> void:
	var h := _filled()
	assert_float(h.position_of(1, 500, 129).x).is_equal(129.0)


func test_unknown_entity_gets_the_fallback() -> void:
	var h := _filled()
	assert_vector(h.position_of(99, 125, 129, Vector3(7, 7, 7))).is_equal(Vector3(7, 7, 7))


func test_history_never_grows_past_its_window() -> void:
	var h := PositionHistory.new(250.0, 60)
	for t in 1000:
		h.record(t, {1: Vector3.ZERO})
	assert_int(h._ticks.size()).is_equal(16)


func test_empty_history_returns_nothing() -> void:
	assert_dict(PositionHistory.new().at(5, 10)).is_empty()
