extends GdUnitTestSuite
## Finition de l'image des arènes (rendu AAA du 2026-12-06) : `ArenaGrade.apply_finish` pose netteté, aberration et
## grain de `arena_grade.json > finish` sur `post_finish.gdshader` ; la qualité basse ne garde que la vignette.

const ArenaGrade := preload("res://src/levels/arena/arena_grade.gd")
const GameData := preload("res://src/core/game_data.gd")
const FINISH := preload("res://assets/shaders/post_finish.gdshader")


func before() -> void:
	GameData.load_all()


func _mat() -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = FINISH
	return m


func test_finish_block_stays_subtle() -> void:
	var f := ArenaGrade.finish()
	assert_float(float(f.get("sharpen", -1.0))).is_between(0.0, 0.8)   # au-delà, halos
	assert_float(float(f.get("aberration", -1.0))).is_between(0.0, 0.004)   # ≤ 6 px en 1600 : pas d'effet « verre »
	assert_float(float(f.get("grain", -1.0))).is_between(0.0, 0.06)


func test_apply_finish_sets_the_effects_from_data() -> void:
	var m := _mat()
	var f := {"sharpen": 0.35, "aberration": 0.0018, "aberration_inner": 0.5, "grain": 0.035, "grain_highlights": 0.3,
		"grain_fps": 24.0}
	ArenaGrade.apply_finish(m, f, 2)
	assert_float(float(m.get_shader_parameter("sharpen"))).is_equal_approx(0.35, 0.0001)
	assert_float(float(m.get_shader_parameter("aberration"))).is_equal_approx(0.0018, 0.00001)
	assert_float(float(m.get_shader_parameter("grain"))).is_equal_approx(0.035, 0.0001)


func test_low_quality_keeps_only_the_vignette() -> void:
	var m := _mat()
	ArenaGrade.apply_finish(m, {"sharpen": 0.35, "aberration": 0.0018, "grain": 0.035}, 0)
	for k: String in ["sharpen", "aberration", "grain"]:
		assert_float(float(m.get_shader_parameter(k))).is_equal(0.0)
	# Rappel en qualité haute : valeurs absolues, rien d'accumulé
	ArenaGrade.apply_finish(m, {"sharpen": 0.35}, 2)
	ArenaGrade.apply_finish(m, {"sharpen": 0.35}, 2)
	assert_float(float(m.get_shader_parameter("sharpen"))).is_equal_approx(0.35, 0.0001)
