# Story 3-3 : signaux de télémétrie du contrôleur (CA-09, partie existante)
extends GdUnitTestSuite

const PlayerScript := preload("res://src/gameplay/player/player.gd")


func test_movement_signals_exist() -> void:
	var names: Array[String] = []
	for s in (PlayerScript as Script).get_script_signal_list():
		names.append(s["name"])
	for expected in ["jumped", "dashed", "landed"]:
		assert_bool(names.has(expected)).is_true()
