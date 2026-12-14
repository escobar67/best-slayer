extends GdUnitTestSuite
## Couvre : direction artistique globale (2026-12-14, design/art/direction-artistique.md § 7, § 10 et § 12 lot 2) —
## matière commune des boss (bosses.json > <boss> > model : saturation, tint ; boss_model.gd > look_options).
## Présentation seule.

const BossModel := preload("res://src/gameplay/bosses/boss_model.gd")
const GameData := preload("res://src/core/game_data.gd")
const BOSSES: Array[String] = ["contremaitre", "mere_crachat", "astrarique", "grand_recycleur"]


func test_look_options_passes_saturation_and_tint() -> void:
	# Arrange
	var cfg := {"saturation": 0.5, "tint": "#D8DCE2"}
	# Act
	var opts := BossModel.look_options(cfg)
	# Assert
	assert_float(float(opts["saturation"])).is_equal(0.5)
	assert_str(str(opts["tint"])).is_equal("#D8DCE2")


func test_data_keeps_boss_bodies_in_the_world_palette() -> void:
	# Règle § 10.3 : comme les ennemis, le corps d'un boss est ramené vers la palette du monde (saturation de texture
	# < 1) ; la teinte commune n'est jamais une couleur réservée (quasi neutre). Le point lumineux reste saturé.
	var data := GameData.get_domain("bosses")
	for id in BOSSES:
		var model: Dictionary = (data.get(id, {}) as Dictionary).get("model", {})
		var opts := BossModel.look_options(model)
		assert_float(float(opts.get("saturation", 1.0))).override_failure_message(id).is_less(1.0)
		var tint := Color.html(str(opts.get("tint", "#FFFFFF")))
		assert_float(tint.s).override_failure_message(id).is_less(0.15)
