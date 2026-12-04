extends GdUnitTestSuite
## Régression de l'audit du 2026-12-04, point 15 : le sol des arènes reste mat au centre (bible artistique §6).
## Humidité et flaques montent vers la périphérie seulement (masque radial) ; au centre, ≤ CENTER_MAX quel que soit
## le réglage d'humidité de l'éclairage (nuit, jour, classique).

const FloorWetMask := preload("res://src/levels/arena/floor_wet_mask.gd")
const GameData := preload("res://src/core/game_data.gd")
## Plafond d'humidité au centre demandé par l'audit (la bible demande un centre mat)
const CENTER_MAX := 0.15
const FLOOR_SHADER := "res://assets/shaders/arena_floor.gdshader"
const ASPHALT_SHADER := "res://assets/shaders/radome/radome_asphalt.gdshader"


func before() -> void:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()


func _cour_mask() -> Dictionary:
	return GameData.get_domain("arena_layout").get("floor_wet_mask", {})


func _radome_puddles() -> Dictionary:
	return (GameData.get_domain("arena_radome")["decor_detail"] as Dictionary).get("puddles", {})


## Humidités pleines de la Cour : rendu peint de nuit et de jour, et le pire cas (humidité 1)
func _cour_amounts() -> Array[float]:
	var layout := GameData.get_domain("arena_layout")
	return [float(layout["lighting_peint"]["floor_wet"]), float(layout["lighting_peint_jour"]["floor_wet"]), 1.0]


func test_cour_floor_is_matte_at_the_centre_for_every_lighting() -> void:
	for amount: float in _cour_amounts():
		assert_float(FloorWetMask.at(0.0, amount, _cour_mask())).is_less_equal(CENTER_MAX)


func test_cour_floor_keeps_its_full_wetness_at_the_periphery() -> void:
	var m := FloorWetMask.normalized(_cour_mask())
	var amount := float(GameData.get_domain("arena_layout")["lighting_peint"]["floor_wet"])
	assert_float(FloorWetMask.at(float(m["outer"]), amount, m)).is_equal_approx(amount, 0.0001)


func test_radome_puddles_stay_out_of_the_centre() -> void:
	var p := _radome_puddles()
	assert_float(FloorWetMask.at(0.0, float(p.get("amount", 0.5)), p)).is_less_equal(CENTER_MAX)
	assert_float(FloorWetMask.at(0.0, 1.0, p)).is_less_equal(CENTER_MAX)


func test_radome_puddles_reach_full_amount_before_the_track_edge() -> void:
	var p := _radome_puddles()
	var m := FloorWetMask.normalized(p)
	var edge := float(GameData.get_domain("arena_radome")["play_radius"])
	assert_float(float(m["outer"])).is_less_equal(edge)
	assert_float(FloorWetMask.at(edge, float(p["amount"]), p)).is_equal_approx(float(p["amount"]), 0.0001)


func test_mask_rises_monotonically_from_centre_to_edge() -> void:
	var mask := {"center": 0.1, "inner": 10.0, "outer": 22.0}
	var prev := -1.0
	for r in range(0, 31, 2):
		var w := FloorWetMask.at(float(r), 0.72, mask)
		assert_float(w).is_greater_equal(prev)
		prev = w
	assert_float(FloorWetMask.at(0.0, 0.72, mask)).is_equal_approx(0.1, 0.0001)
	# Une humidité déjà sous le plafond (Cour de jour) n'est jamais augmentée au centre
	assert_float(FloorWetMask.at(0.0, 0.05, mask)).is_equal_approx(0.05, 0.0001)


func test_empty_mask_is_neutral() -> void:
	assert_float(FloorWetMask.at(0.0, 0.72, {})).is_equal_approx(0.72, 0.0001)


func test_floor_shaders_declare_the_mask_uniforms() -> void:
	for path: String in [FLOOR_SHADER, ASPHALT_SHADER]:
		var code := (load(path) as Shader).code
		for u: String in ["wet_center", "wet_inner", "wet_outer"]:
			assert_str(code).contains("uniform float " + u)


func test_apply_pushes_the_mask_into_the_material() -> void:
	var mat := ShaderMaterial.new()
	mat.shader = load(FLOOR_SHADER) as Shader
	FloorWetMask.apply(mat, _cour_mask())
	var m := FloorWetMask.normalized(_cour_mask())
	assert_float(float(mat.get_shader_parameter("wet_center"))).is_equal_approx(float(m["center"]), 0.0001)
	assert_float(float(mat.get_shader_parameter("wet_outer"))).is_equal_approx(float(m["outer"]), 0.0001)
