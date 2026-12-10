# Audit AAA 2026-12-09, constat 11 : chiffres qui se chevauchent au centre de l'écran (« 36 12 36 48 30 »).
# Au plus `feedback.json > numbers > max_on_screen` chiffres à la fois ; les plus gros restent.
extends GdUnitTestSuite

const M := preload("res://src/core/feedback/damage_number_model.gd")


func test_room_left_returns_minus_one() -> void:
	# Act
	var slot: int = M.cap_slot([10.0, 30.0], 5.0, 6)
	# Assert
	assert_int(slot).is_equal(-1)


func test_bigger_number_takes_the_smallest_slot() -> void:
	# Arrange
	var live := [30.0, 12.0, 48.0]
	# Act
	var slot: int = M.cap_slot(live, 36.0, 3)
	# Assert : le 12 cède sa place
	assert_int(slot).is_equal(1)


func test_smaller_number_is_not_shown_when_full() -> void:
	assert_int(M.cap_slot([30.0, 12.0, 48.0], 12.0, 3)).is_equal(-2)
	assert_int(M.cap_slot([30.0, 12.0, 48.0], 4.0, 3)).is_equal(-2)


func test_zero_cap_disables_the_limit() -> void:
	assert_int(M.cap_slot([1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0], 0.5, 0)).is_equal(-1)


func test_cap_comes_from_data() -> void:
	var cfg := (JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/feedback.json")) as Dictionary)
	assert_int(int((cfg["numbers"] as Dictionary).get("max_on_screen", 0))).is_equal(6)


## En scène : 10 ennemis touchés coup sur coup (10, 20 … 100) → 6 chiffres au plus, les 6 plus gros.
func test_ten_targets_show_six_biggest_numbers() -> void:
	# Arrange
	var feedback: Node = get_tree().root.get_node("Feedback")
	var arena: Node3D = auto_free(Node3D.new())
	add_child(arena)
	var targets: Array[Node3D] = []
	for i in 10:
		var t := Node3D.new()
		arena.add_child(t)
		t.position = Vector3(i * 2.0, 0.0, 0.0)
		targets.append(t)
	# Act
	for i in 10:
		feedback.call("number", targets[i], targets[i].global_position + Vector3.UP * 2.0, (i + 1) * 10.0)
	# Assert
	var shown: Array[float] = []
	for c: Node in arena.get_children():
		if c is Label3D and not c.has_meta(&"evicted") and not c.is_queued_for_deletion():
			shown.append(float(c.get_meta(&"amount", 0.0)))
	shown.sort()
	assert_array(shown).is_equal([50.0, 60.0, 70.0, 80.0, 90.0, 100.0])
