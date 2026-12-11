extends GdUnitTestSuite
## Rouages d'épaule du Grand Recycleur (rouages_vivants.gd) : vitesse de rotation, étincelles, réglages.

const RouagesVivants := preload("res://src/gameplay/bosses/rouages_vivants.gd")
const GameData := preload("res://src/core/game_data.gd")


func test_a_gear_at_60_rpm_turns_a_full_circle_in_one_second() -> void:
	assert_float(RouagesVivants.angle_after(60.0, 0.25)).is_equal_approx(TAU * 0.25, 0.0001)
	assert_float(RouagesVivants.angle_after(60.0, 1.0)).is_equal_approx(0.0, 0.0001)


func test_sparks_come_back_within_the_configured_interval() -> void:
	var cfg := {"spark_every_s": [0.5, 1.6]}
	for n in 20:
		var d := RouagesVivants.spark_delay(1, n, cfg)
		assert_float(d).is_between(0.5, 1.6)
	assert_float(RouagesVivants.spark_delay(0, 3, cfg)).is_equal(RouagesVivants.spark_delay(0, 3, cfg))


func test_the_recycleur_gears_spin_on_its_shoulder_saws() -> void:
	var model_cfg: Dictionary = GameData.get_domain("bosses")["grand_recycleur"]["model"]
	var model := (load(str(model_cfg["scene"])) as PackedScene).instantiate()
	add_child(model)
	var node := RouagesVivants.install(model, model_cfg["rouages_vivants"])
	assert_object(node).is_not_null()
	assert_float(float(model_cfg["rouages_vivants"]["rpm"])).is_greater(100.0)   # « à plein régime »
	model.queue_free()
